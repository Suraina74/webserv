import sys

sys.stdout.buffer.write(
    b"Content-Type: text/html; charset=utf-8\r\n\r\n"
    b"<!doctype html><html><body><h1>Hello from Python CGI!</h1></body></html>\n"
)
