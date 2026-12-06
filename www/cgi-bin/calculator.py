import os
import sys
from decimal import Decimal, DecimalException, InvalidOperation
from html import escape
from operator import add, mul, sub, truediv
from urllib.parse import parse_qs


OPERATIONS = {
    "add": ("Add", "+", add),
    "subtract": ("Subtract", "−", sub),
    "multiply": ("Multiply", "×", mul),
    "divide": ("Divide", "÷", truediv),
}


def calculate(first, operation, second):
    if operation not in OPERATIONS:
        return "Choose a valid operation."

    try:
        left = Decimal(first)
        right = Decimal(second)
    except InvalidOperation:
        return "Enter a valid number in both fields."
    if not left.is_finite() or not right.is_finite():
        return "Enter a finite number in both fields."
    if operation == "divide" and right.is_zero():
        return "Cannot divide by zero."

    _, symbol, apply_operation = OPERATIONS[operation]
    try:
        result = apply_operation(left, right)
    except DecimalException:
        return "The calculation is outside the supported numeric range."
    return f"{left} {symbol} {right} = {result}"


def main():
    fields = parse_qs(os.environ.get("QUERY_STRING", ""), keep_blank_values=True)
    first = fields.get("a", [""])[0]
    second = fields.get("b", [""])[0]
    operation = fields.get("op", ["add"])[0]
    result = calculate(first, operation, second) if fields else ""

    options = []
    for key, (label, symbol, _) in OPERATIONS.items():
        selected = " selected" if key == operation else ""
        options.append(f'<option value="{key}"{selected}>{label} ({symbol})</option>')

    body = f"""<!doctype html>
<html lang="en">
<head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>Calculator</title>
    <style>
        body {{ margin: 0; background: #e4e2dc; color: #1f1f1f; font: 1rem Tahoma, Verdana, sans-serif; }}
        main {{ max-width: 24rem; margin: 2rem auto; padding: 1.5rem; background: #fcfcfa; border: 1px solid #808080; }}
        h1 {{ color: #0a246a; }}
        form {{ display: grid; gap: .75rem; }}
        label {{ display: grid; gap: .3rem; }}
        input, select, button {{ font: inherit; padding: .5rem; }}
        button {{ justify-self: start; background: #d4d0c8; cursor: pointer; }}
        output {{ display: block; margin-top: 1rem; font-weight: bold; overflow-wrap: anywhere; }}
        @media (max-width: 30rem) {{ main {{ margin: 1rem; }} }}
    </style>
</head>
<body>
    <main>
        <a href="/lstCgi.html">Back to CGI scripts</a>
        <h1>Calculator</h1>
        <form method="get">
            <label for="a">First number
                <input id="a" name="a" type="number" step="any" value="{escape(first)}" required>
            </label>
            <label for="op">Operation
                <select id="op" name="op">{"".join(options)}</select>
            </label>
            <label for="b">Second number
                <input id="b" name="b" type="number" step="any" value="{escape(second)}" required>
            </label>
            <button type="submit">Calculate</button>
            <output for="a op b">{escape(result)}</output>
        </form>
    </main>
</body>
</html>
"""
    sys.stdout.buffer.write(b"Content-Type: text/html; charset=utf-8\r\n\r\n")
    sys.stdout.buffer.write(body.encode("utf-8"))


if __name__ == "__main__":
    main()
