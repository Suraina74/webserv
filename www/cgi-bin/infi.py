import sys


PAGE = """<!doctype html>
<html lang="en">
<head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>Calculator timeout demo</title>
    <style>
        body { margin: 0; background: #e4e2dc; color: #1f1f1f; font: 1rem Tahoma, Verdana, sans-serif; }
        main { max-width: 24rem; margin: 2rem auto; padding: 1.5rem; background: #fcfcfa; border: 1px solid #808080; }
        h1 { color: #0a246a; }
        form { display: grid; gap: .75rem; }
        label { display: grid; gap: .3rem; }
        input, select, button { font: inherit; padding: .5rem; }
        button { justify-self: start; background: #d4d0c8; cursor: pointer; }
        button:disabled { cursor: wait; }
        .status { display: flex; align-items: center; gap: .5rem; min-height: 1.5rem; }
        .spinner {
            width: 1rem;
            height: 1rem;
            border: .2rem solid #d4d0c8;
            border-top-color: #0a246a;
            border-radius: 50%;
            animation: spin .7s linear infinite;
        }
        @keyframes spin { to { transform: rotate(360deg); } }
        @media (prefers-reduced-motion: reduce) { .spinner { animation: none; } }
        @media (max-width: 30rem) { main { margin: 1rem; } }
    </style>
</head>
<body>
    <main>
        <a href="/lstCgi.html">Back to CGI scripts</a>
        <h1>Calculator timeout demo</h1>
        <form id="calculator">
            <label for="a">First number
                <input id="a" name="a" type="number" step="any" required>
            </label>
            <label for="op">Operation
                <select id="op" name="op">
                    <option value="add">Add (+)</option>
                    <option value="subtract">Subtract (−)</option>
                    <option value="multiply">Multiply (×)</option>
                    <option value="divide">Divide (÷)</option>
                </select>
            </label>
            <label for="b">Second number
                <input id="b" name="b" type="number" step="any" required>
            </label>
            <button type="submit">Calculate</button>
        </form>
        <p class="status" role="status">
            <span class="spinner" id="spinner" aria-hidden="true" hidden></span>
            <span id="message"></span>
        </p>
        <noscript>Enable JavaScript to run the timeout demo.</noscript>
    </main>
    <script>
        const form = document.getElementById("calculator");
        const button = form.querySelector("button");
        const spinner = document.getElementById("spinner");
        const message = document.getElementById("message");
        const demoTimeoutMs = 1000;

        form.addEventListener("submit", (event) => {
            event.preventDefault();
            if (button.disabled) return;

            button.disabled = true;
            form.setAttribute("aria-busy", "true");
            spinner.hidden = false;
            message.textContent = "Calculating…";

            window.setTimeout(() => {
                spinner.hidden = true;
                message.textContent = "Request timed out (simulated).";
                form.removeAttribute("aria-busy");
                button.disabled = false;
            }, demoTimeoutMs);
        });
    </script>
</body>
</html>
"""

if __name__ == "__main__":
    sys.stdout.buffer.write(b"Content-Type: text/html; charset=utf-8\r\n\r\n")
    sys.stdout.buffer.write(PAGE.encode("utf-8"))
