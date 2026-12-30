# Webserv evaluation checklist

Reviewed commit `c432641` on `WenxuanDev` against the [Webserv subject, version 24.0](en.subject.pdf) and a [public copy of the 42 evaluation sheet](https://42evals.slddl.ovh/Cursus/Webserv/). This review follows Codam's allowance for C++11. The public sheet may differ from the current campus evaluation.

**Start with items 1–5.** The socket error handling conflicts with the subject, and a slow CGI request terminated the entire server twice during testing. The external function list in item 5 needs campus confirmation.

The 24 items below include confirmed failures, code review findings and one optional feature. Check off each item after verifying the result. File links refer to the reviewed revision.

## Test results

Tests ran in an isolated copy using Chromium, curl, Python, Siege and Valgrind.

| Check | Result |
|---|---|
| C++11 build, Makefile targets and repeat build | Passed without unnecessary relinking |
| Configuration tests | 11 of 12 passed. The test script lacks an expectation for `autoindex.config` |
| HTTP parser tests | 14 of 14 passed |
| Evaluation tests in [webserv_test.sh](webserv_test.sh) | 31 of 31 passed |
| Siege on an empty page | 21,999 of 22,000 requests succeeded across four runs. Availability ranged from 99.99% to 100% |
| Multipart body limit of 1 KiB | Both fixed-length and chunked requests returned 201 at 1,023 and 1,024 bytes and 413 at 1,025 bytes |
| Chromium upload using [standard.config](evaluation/config/standard.config) | Failed with 405. The selected file was absent from the submitted form |
| Binary upload and retrieval | Stored bytes were correct. The downloaded file contained one extra newline |
| CGI taking 1.5 seconds | Server exited with status 1 and logged `map::at` |
| CGI child processes | Five requests left five zombie processes |
| Valgrind after four CGI requests | 448 bytes definitely lost and 1,048 bytes indirectly lost, totaling 1,496 bytes |

The Siege runs covered static GET requests. They did not exercise CGI cleanup or long-running workloads.

## Critical issues and evaluation risks

- [ ] **1. Remove forbidden socket error checks.** [Client.cpp:206](src/serverProcess/Client.cpp#L206) and [Client.cpp:268](src/serverProcess/Client.cpp#L268) inspect `errno` after `recv()` and `send()`. Follow the return-value and cleanup rules in subject section IV.1. The public evaluation sheet treats this as a grade-zero condition.
- [ ] **2. Keep the server running after a CGI timeout.** [removeClient()](src/serverProcess/ServerInfo.cpp#L33) erases the client while its pipes remain registered. The [event loop](src/serverProcess/eventLoop.cpp#L88) then looks up a missing client. Clean up the child, pipes and ownership records together. Verify that a slow CGI returns an error and a subsequent GET succeeds.
- [ ] **3. Reap CGI children.** [CGI.cpp:125](src/serverProcess/CGI.cpp#L125) calls `fork()` without a corresponding `waitpid()`. Collect exit statuses without blocking the event loop. Verify that successful, failed and timed-out scripts leave no zombies.
- [ ] **4. Release CGI allocations.** The parent retains the environment array and strings allocated in [CGI.cpp:101](src/serverProcess/CGI.cpp#L101). Release them on every exit path and repeat the Valgrind check.
- [ ] **5. Confirm the permitted external functions.** The subject's list on page 6 omits [`inet_ntop()`](src/serverProcess/eventLoop.cpp#L36), [`getcwd()`](src/serverProcess/CGI.cpp#L215), [`_exit()`](src/serverProcess/CGI.cpp#L143), [`perror()`](src/serverProcess/eventLoop.cpp#L26) and [`remove()`](src/serverProcess/routerUtils.cpp#L117). Check Codam's interpretation before replacing any of them.

## HTTP and file handling

- [ ] **6. Preserve file bytes on download.** [routerUtils.cpp:162](src/serverProcess/routerUtils.cpp#L162) appends a newline after every line. The 3,420-byte `icon.png` became 3,421 bytes. Compare downloaded files byte-for-byte, including binary data and text without a final newline.
- [ ] **7. Report failed uploads accurately.** [fileOperations.cpp:41](src/HttpParser/fileOperations.cpp#L41) overwrites the error status with 201. An unwritable directory produced 201 without creating a file. Check opening, writing and closing before reporting success.
- [ ] **8. Enforce body limits during reception.** [router.cpp:49](src/serverProcess/router.cpp#L49) checks the limit after buffering the body. Reject an oversized declared length as soon as headers are available and enforce the decoded limit incrementally for chunked bodies.
- [ ] **9. Separate POST body handling from multipart parsing.** [parseHeaders.cpp:108](src/HttpParser/parseHeaders.cpp#L108) rejects plain text and URL-encoded CGI forms with 415. Both small and oversized plain-text requests returned 415 in the body-limit test. Pass decoded bodies to CGI and apply multipart rules where required for uploads.
- [ ] **10. Parse chunks by their declared sizes.** [Client.cpp:78](src/serverProcess/Client.cpp#L78) and [parseBody.cpp:219](src/HttpParser/parseBody.cpp#L219) search for a terminator anywhere in the data. A valid payload containing that sequence reached CGI as an empty body. Test embedded delimiters and split chunks against [RFC 9112, section 7.1](https://www.rfc-editor.org/rfc/rfc9112.html#section-7.1).
- [ ] **11. Handle encoded filenames consistently.** The [directory listing](src/serverProcess/routerUtils.cpp#L51) encodes filenames, but [request parsing](src/HttpParser/parseRL.cpp#L98) leaves the path encoded. Uploading `demo file.txt` succeeded and retrieving `demo%20file.txt` returned 404. Decode and validate the path before filesystem lookup.
- [ ] **12. Correct response statuses, headers and bodies.** Review [routerUtils.cpp:112](src/serverProcess/routerUtils.cpp#L112), [Response.cpp:112](src/HttpParser/Response.cpp#L112) and [CGI.cpp:237](src/serverProcess/CGI.cpp#L237).
  - Return an appropriate permission error for a denied DELETE. The test returned 404.
  - Include [`Allow` on 405](https://www.rfc-editor.org/rfc/rfc9110.html#section-10.2.1) and omit [`Content-Length` on 204](https://www.rfc-editor.org/rfc/rfc9110.html#section-8.6).
  - Serve the configured or default error body for CGI failures.
  - Serve the actual file when directly requesting `/errors/404.html`. The test returned 200 with an empty body.

## CGI implementation

- [ ] **13. Match the configured CGI extension.** [router.cpp:94](src/serverProcess/router.cpp#L94) searches for `.py` anywhere in the path. Match the script extension precisely and keep trailing path information separate. One working CGI type satisfies the mandatory interpreter count.
- [ ] **14. Forward applicable request headers to CGI.** [CGI.cpp:32](src/serverProcess/CGI.cpp#L32) omits HTTP request headers from the environment. A test header was missing from `HTTP_X_TEST`. Review [RFC 3875, section 4.1](https://www.rfc-editor.org/rfc/rfc3875.html#section-4.1).
- [ ] **15. Parse CGI response headers.** [CGI.cpp:223](src/serverProcess/CGI.cpp#L223) returned 200 for a script specifying `Status: 201 Created` and 502 for LF-only headers. Handle CGI status, header order, line endings and additional headers such as `Location` and `Set-Cookie`.
- [ ] **16. Make CGI cleanup safe on every path.** [CGI.cpp:200](src/serverProcess/CGI.cpp#L200) closes descriptors without resetting them to `-1`, creating a double-close risk. Remove finished [CGI records](src/serverProcess/ServerInfo.cpp#L71), guard against `SIGPIPE`, and contain setup and pipe errors within the affected request.

## Browser and configuration

- [ ] **17. Repair the browser upload form.** [uploads.html:25](www/uploads.html#L25) submits to `/uploads`, while [standard.config:23](evaluation/config/standard.config#L23) accepts uploads at `/upload`. The [file input](www/uploads.html#L48) also lacks a `name`. Verify upload, retrieval and deletion from the demo.
- [ ] **18. Fix the homepage redirect check.** [index.html:1022](www/index.html#L1022) requests `/redirect` and gets 404. The configured [`/old-page` route](evaluation/config/standard.config#L36) redirects correctly.
- [ ] **19. Demonstrate a real CGI timeout.** [infi.py:76](www/cgi-bin/infi.py#L76) simulates a timeout in browser JavaScript. After resolving item 2, test a script that actually exceeds the server timeout and verify that the server remains responsive.
- [ ] **20. Handle partial port conflicts explicitly.** [eventLoop.cpp:236](src/serverProcess/eventLoop.cpp#L236) continues after a failed bind. When one port was occupied, the second process still started on its free port. Consider failing startup and closing all listeners when a required address is unavailable.

## Build, tests and documentation

- [ ] **21. Track header dependencies.** The [Makefile rule](Makefile#L32) only tracks source files. A simulated update to `inc/Client.hpp` triggered no rebuild. Verify that changes to headers rebuild dependent objects and an unchanged build does nothing.
- [ ] **22. Complete the test script.** [webserv_test.sh:86](webserv_test.sh#L86) has no expected result for [autoindex.config](evaluation/config/autoindex.config). The server independently returned a directory listing on port 8090. Add this case and regression checks for the failures above.
- [ ] **23. Review the README.** Document working demo URLs, configuration syntax, interpreter requirements and test instructions. Check the [AI usage disclosure](README.md#L92) against the assistance used throughout the project.

## Optional scope

- [ ] **24. Virtual hosting by hostname.** [eventLoop.cpp:39](src/serverProcess/eventLoop.cpp#L39) selects the server by listener. The bundled subject explicitly excludes virtual hosting from mandatory scope on page 9.

### Bonus features

- [ ] Demonstrate cookies and session management.
- [ ] Support multiple CGI interpreter types.

### Additional performance checks

- Reduce repeated copies of the [incoming request](src/serverProcess/Client.cpp#L222) and [full request getter](src/HttpParser/Request.cpp#L138).
- Bound incomplete headers and CGI output, and measure memory use when serving large files.
- Test the [one-second timeout](inc/Client.hpp#L7) with slow clients and the [listen backlog of 10](src/serverProcess/eventLoop.cpp#L266) under bursts of connections.

## Suggested division of work

| Area | Checklist items |
|---|---|
| Server and CGI | 1–5, 13–16, 20 |
| HTTP parser and file handling | 6–12 |
| Configuration, browser, tests and documentation | 17–19, 21–23 |

Keep item 24 and the bonus features separate from mandatory evaluation preparation.
