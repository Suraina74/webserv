import sys

sys.stdout.buffer.write(
    b"Content-Type: text/html; charset=utf-8\r\n\r\n"
    b"""<!doctype html>
<html lang="en">
<head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>Python CGI</title>
    <style>
        body {
            display: grid;
            place-items: center;
            min-height: 100vh;
            margin: 0;
            text-align: center;
        }
    </style>
</head>
<body>
    <main>
        <a href="/lstCgi.html">Back to CGI scripts</a>
        <h1>Hello from Python CGI!</h1>
    </main>
</body>
</html>
"""
)
