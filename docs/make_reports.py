#!/usr/bin/env python3
"""Builds docs/Task1_Report.pdf and docs/Task2_Report.pdf from the real program output."""
import re, subprocess, os
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import cm
from reportlab.lib import colors
from reportlab.lib.styles import getSampleStyleSheet, ParagraphStyle
from reportlab.platypus import (SimpleDocTemplate, Paragraph, Spacer, Table, TableStyle,
                                Preformatted, Image, KeepTogether)
from PIL import Image as PILImage

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, "docs")
def run(*args):
    return subprocess.run(args, cwd=ROOT, capture_output=True, text=True).stdout

ss = getSampleStyleSheet()
BODY = ParagraphStyle("b", parent=ss["BodyText"], fontSize=9.3, leading=12.2, spaceAfter=4)
H1 = ParagraphStyle("h1", parent=ss["Heading1"], fontSize=15, spaceAfter=2, textColor=colors.HexColor("#1f3a5f"))
H2 = ParagraphStyle("h2", parent=ss["Heading2"], fontSize=11.5, spaceBefore=9, spaceAfter=3, textColor=colors.HexColor("#1f3a5f"))
H3 = ParagraphStyle("h3", parent=ss["Heading3"], fontSize=9.8, spaceBefore=6, spaceAfter=2)
META = ParagraphStyle("m", parent=BODY, textColor=colors.HexColor("#555555"), fontSize=9)
CELL = ParagraphStyle("c", parent=BODY, fontSize=8, leading=9.6, spaceAfter=0)
CELLB = ParagraphStyle("cb", parent=CELL, fontName="Helvetica-Bold", textColor=colors.white)
CODE = ParagraphStyle("code", fontName="Courier", fontSize=7.4, leading=8.8, backColor=colors.HexColor("#f4f5f8"),
                      borderPadding=4, spaceAfter=6, spaceBefore=2)

def esc(s): return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
def P(t, st=BODY): return Paragraph(t, st)
def code(t): return Preformatted(t.rstrip("\n"), CODE)
def table(rows, widths, header=True, mono_cols=()):
    data = []
    for i, r in enumerate(rows):
        out = []
        for j, c in enumerate(r):
            if i == 0 and header: out.append(Paragraph(esc(str(c)), CELLB))
            elif j in mono_cols: out.append(Paragraph('<font name="Courier">%s</font>' % esc(str(c)), CELL))
            else: out.append(Paragraph(c if str(c).startswith("<") else esc(str(c)), CELL))
        data.append(out)
    t = Table(data, colWidths=[w * cm for w in widths], repeatRows=1 if header else 0)
    st = [("GRID", (0, 0), (-1, -1), 0.4, colors.HexColor("#b8bdc9")), ("VALIGN", (0, 0), (-1, -1), "TOP"),
          ("TOPPADDING", (0, 0), (-1, -1), 2), ("BOTTOMPADDING", (0, 0), (-1, -1), 2)]
    if header: st.append(("BACKGROUND", (0, 0), (-1, 0), colors.HexColor("#1f3a5f")))
    for i in range(1, len(rows)):
        if i % 2 == 0: st.append(("BACKGROUND", (0, i), (-1, i), colors.HexColor("#f4f5f8")))
    t.setStyle(TableStyle(st)); return t
def image(path, width_cm):
    w, h = PILImage.open(path).size
    return Image(path, width=width_cm * cm, height=width_cm * cm * h / w)

def build(path, story, title):
    def foot(c, d):
        c.saveState(); c.setFont("Helvetica", 7.5); c.setFillColor(colors.grey)
        c.drawString(1.8 * cm, 1.0 * cm, title); c.drawRightString(A4[0] - 1.8 * cm, 1.0 * cm, "Page %d" % d.page); c.restoreState()
    SimpleDocTemplate(path, pagesize=A4, leftMargin=1.8 * cm, rightMargin=1.8 * cm, topMargin=1.6 * cm,
                      bottomMargin=1.6 * cm, title=title, author="Munezero Olivier Douglas").build(story, onFirstPage=foot, onLaterPages=foot)

def header(title, sub):
    return [P(title, H1), P(sub, META),
            P("Munezero Olivier Douglas &nbsp;|&nbsp; Group 11 &nbsp;|&nbsp; Student ID: ____________ &nbsp;|&nbsp; Course: Data Structures and Algorithms", META),
            Spacer(1, 4)]

# =============================================================== TASK 1
t1 = run("./moisture_cli")
tree = t1.split("=== (a)")[1].split("\n\n")[0]
tree = "\n".join(l for l in tree.splitlines()[2:])
tac = re.search(r"--- Three-address code ---\n(.*?)  --- Stack VM", t1, re.S).group(1)
vm = re.search(r"--- Stack VM program ---\n(.*?)  VM result", t1, re.S).group(1)
R = "(moisture < 35 || dry_soil == 1) && !soil_wet"
tests1 = []
for v, exp in [("moisture=32,dry_soil=0,soil_wet=0", 1), ("moisture=50,dry_soil=0,soil_wet=0", 0),
               ("moisture=50,dry_soil=1,soil_wet=0", 1), ("moisture=20,dry_soil=1,soil_wet=1", 0)]:
    got = re.search(r"Result: (\d)", run("./moisture_cli", R, v)).group(1)
    tests1.append([R, v, str(exp), got, "PASS" if int(got) == exp else "FAIL"])
got = re.search(r"Result: (\d)", run("./moisture_cli", "moisture < 40 && dry_soil == 1", "moisture=32,dry_soil=1,soil_wet=0")).group(1)
tests1.append(["moisture < 40 && dry_soil == 1", "moisture=32,dry_soil=1,soil_wet=0", "1", got, "PASS" if got == "1" else "FAIL"])

s = []
s += header("Task 1 - Moisture Rule Compiler (Binary Tree AST)", "Concise technical report")
s.append(P("1. AST Design &amp; Complexity", H2))
s.append(P("Each rule is parsed into a binary expression tree. A <font name='Courier'>Node</font> has a kind (number, condition name or operator), "
           "an operator string, a value or name, and <font name='Courier'>left/right</font> children. The unary operator <font name='Courier'>!</font> "
           "uses only the left child (<font name='Courier'>right == NULL</font>). Leaves are numbers (<font name='Courier'>VAL</font>) and condition names "
           "(<font name='Courier'>COND</font>); internal nodes are operators (<font name='Courier'>OP</font>)."))
s.append(P("<b>Operator precedence becomes recursion depth.</b> There is one parser function per precedence level. A function obtains its operands "
           "by calling the function of the next higher level, so tighter operators finish first and end up deeper in the tree (evaluated first). "
           "Binary levels use a loop, which makes them left-associative. A parenthesis calls back to the lowest level, <font name='Courier'>parse_or</font>."))
s.append(table([
    ["Level", "Parser function", "Operators", "AST node produced"],
    ["1 (lowest)", "parse_or", "||", "OP(||), left-associative loop"],
    ["2", "parse_and", "&&", "OP(&&), left-associative loop"],
    ["3", "parse_rel", "<  >  <=  >=  ==  !=", "OP(rel) with two children"],
    ["4", "parse_unary", "!", "OP(!) with one child (recursive for !!x)"],
    ["5 (highest)", "parse_primary", "number, name, ( ... )", "VAL / COND leaf; a parenthesised group creates no node of its own"],
], [2.3, 3.0, 3.9, 8.2], mono_cols=(1, 2)))
s.append(Spacer(1, 4))
s.append(P("For the irrigation rule the tree has <b>10 nodes</b> and <b>height 4</b> (levels): <font name='Courier'>&amp;&amp;</font> at the root, "
           "<font name='Courier'>||</font> and <font name='Courier'>!</font> below it, then <font name='Courier'>&lt;</font> and <font name='Courier'>==</font>, then the leaves."))
s.append(P("<b>Complexity</b> (n = nodes/tokens in the rule, h = tree height):", BODY))
s.append(table([
    ["Phase", "Time", "Space", "Reason"],
    ["Parsing", "O(n)", "O(n) tree + O(h) recursion", "every character/token is consumed once; no backtracking"],
    ["Traversals (pre/in/post)", "O(n)", "O(h) + O(n) output text", "each node visited once"],
    ["Evaluation", "O(n)", "O(h)", "both children are always visited, so unbound names are always reported"],
    ["Node count, height", "O(n)", "O(h)", "one recursive pass"],
    ["Code generation (TAC)", "O(n)", "O(n) output, O(h) recursion", "post-order walk, one line per operator"],
    ["Code generation (stack VM) + run", "O(n)", "O(n) program, O(n) VM stack", "post-order emit, then one pass over the instructions"],
    ["ast_destroy()", "O(n)", "O(h)", "post-order free of every node"],
], [4.2, 1.6, 4.4, 7.2]))
s.append(P("Safety limits: nesting depth is capped at 200 and the rule at 10,000 nodes, so a hostile input cannot exhaust the C stack or memory. "
           "In the worst case (a long chain such as a || b || c ...) h approaches n, which is still O(n).", BODY))

s.append(P("2. Memory, Error Handling &amp; Test Evidence", H2))
s.append(P("Heap cleanup via ast_destroy()", H3))
s.append(P("Every node is allocated with <font name='Courier'>calloc</font> in one place (<font name='Courier'>new_node</font>). "
           "<font name='Courier'>ast_destroy()</font> frees a tree in post-order (children, then the node) and accepts NULL. It is called when a new rule is compiled, "
           "on <i>Clear</i>, when the window closes, and at the end of the console program. If parsing fails half-way, each parser function destroys the partial left operand "
           "it was holding before returning NULL, so a failed parse leaks nothing. The VM program array from <font name='Courier'>vm_compile()</font> is freed by its caller. "
           "<b>Verification:</b> <font name='Courier'>make test</font> builds with AddressSanitizer + LeakSanitizer + UBSan; the full demo (including all invalid inputs) "
           "ran with no leak or memory-error report."))
s.append(P("Error handling: syntax errors and unbound names (part e)", H3))
s.append(P("The parser never prints or exits. It returns NULL and fills an <font name='Courier'>AstError</font> (message + 0-based position); the UI shows the message in the Result row "
           "and a caret under the faulty column. <b>Unrecognized names</b> are caught in two layers: at <i>parse time</i> against the symbol table (moisture, dry_soil, soil_wet), "
           "and at <i>evaluation time</i> when a known name has no value supplied."))
s.append(table([
    ["Input", "Detected by", "Message"],
    ["(moisture < 35", "parse_primary", "missing closing ')' for the '(' at position 1"],
    ["rain_level > 5", "parse_primary (symbol table)", "unrecognized condition name 'rain_level' (known: moisture, dry_soil, soil_wet)"],
    ["moisture < 35 &&", "parse_primary at end of text", "unexpected end of rule: an operand is expected"],
    ["moisture < 35 ) || dry_soil", "ast_parse (trailing text)", "unmatched ')' - there is no '(' to close"],
    ["moisture = 35", "ast_parse (trailing text)", "'=' is not an operator here; use '=='"],
    ["moisture & dry_soil", "ast_parse (trailing text)", "incomplete operator '&' (did you mean '&&'?)"],
    ["moisture @ 5", "ast_parse (trailing text)", "unexpected '@' after a complete condition"],
    ["(empty rule)", "ast_parse", "the rule is empty"],
    ["valid rule, soil_wet value missing", "ast_eval", "condition 'soil_wet' has no value (unbound)"],
], [4.8, 4.2, 8.4], mono_cols=(0,)))
s.append(P("Build commands", H3))
s.append(code("bash setup_env.sh                 # once: gcc, make, GTK3 dev files (Ubuntu / WSL2)\nmake                              # builds moisture_cli, moisture_gui, converter_cli, converter_gui\n./moisture_gui                    # UI      ./moisture_cli   # console demo of parts a-e\nmake test                         # sanitizer build + leak check\n# manual: gcc -std=c11 -Wall -Wextra -Icommon \\\n#   task1_moisture/moisture_cli.c task1_moisture/ast.c -o moisture_cli -lm"))
s.append(P("Test results", H3))
s.append(table([["Rule", "Values", "Expected", "Actual", "Status"]] + tests1, [6.2, 5.4, 1.7, 1.6, 1.8], mono_cols=(0, 1)))
s.append(P("Part (c): moisture = 32, dry_soil = 0, soil_wet = 0 gives <b>TRUE (1)</b>: 32 &lt; 35 is true, so the OR is true, and !0 is true. "
           "Part (d): total nodes = 10, height = 4. The stack VM result matched the tree evaluator in every run.", BODY))
s.append(P("Sample irrigation AST and TAC / stack-VM output", H3))
s.append(KeepTogether([code(tree), P("<b>Three-address code</b> (values: moisture=32, dry_soil=0, soil_wet=0)", BODY), code(tac),
                       P("<b>Stack VM program</b>", BODY), code(vm)]))
s.append(KeepTogether([P("User interface", H3), image(os.path.join(DOCS, "task1_ui.png"), 12.5)]))
build(os.path.join(DOCS, "Task1_Report.pdf"), s, "DSA Task 1 - Moisture Rule Compiler - Technical Report")

# =============================================================== TASK 2
t2 = run("./converter_cli")
def steps(block, with_output=True):
    rows = []
    if with_output:
        for m in re.finditer(r"\s*(\d+)\. '(.*?)' -> (.*)\n\s+Stack: \[(.*?)\]  Output: (.*)", block):
            rows.append([m.group(1), m.group(2), m.group(3), "[" + m.group(4) + "]", m.group(5)])
    else:
        for m in re.finditer(r"\s*(\d+)\. '(.*?)' -> (.*)\n\s+Stack: \[(.*?)\]", block):
            rows.append([m.group(1), m.group(2), m.group(3), "[" + m.group(4) + "]"])
    return rows
post_block = t2.split("Stack trace (infix -> postfix):")[1].split("Postfix:")[0]
pre_block = t2.split("Stack trace (infix -> prefix):")[1].split("Prefix :")[0]
ev_block = t2.split("=== (d)")[1].split("=== (e)")[0]
post_rows = steps(post_block); pre_rows = steps(pre_block); ev_rows = steps(ev_block, False)

st = run("./converter_cli", "--selftest").splitlines()
expr_rows, err_rows, ntests = [], [], ""
for l in st:
    if l.endswith(("PASS", "FAIL")) and " -> " not in l[20:30] and "(postfix eval)" not in l and not l.startswith("Infix"):
        expr_rows.append([l[0:22].strip(), l[23:37].strip(), l[38:52].strip(), l[53:62].strip(), l.split()[-1]])
    elif l.endswith(("PASS", "FAIL")) and " -> " in l:
        err_rows.append([l.split(" -> ")[0].strip(), l.split(" -> ")[1].rsplit(None, 1)[0].strip(), l.split()[-1]])
    elif "(postfix eval)" in l:
        expr_rows.append([l[0:22].strip(), "(postfix eval)", "", l[53:62].strip(), l.split()[-1]])
    elif "tests," in l: ntests = l.strip()

s = []
s += header("Task 2 - Infix to Postfix / Prefix Converter", "Concise, well-organized technical report")
s.append(P("1. System Architecture &amp; Stack Design", H2))
s.append(P("<b>Separation of concerns.</b> <font name='Courier'>stack.c/.h</font> contains only the Stack ADT. <font name='Courier'>expr.c/.h</font> contains tokenizing, "
           "infix-to-postfix, infix-to-prefix and postfix evaluation; it uses the stacks but does no printing and no I/O. <font name='Courier'>converter_cli.c</font> "
           "(console demo and self-test) and <font name='Courier'>converter_gui.c</font> (GTK window) are thin drivers that call <font name='Courier'>expr.c</font> and show results. "
           "The step-by-step trace is produced by <font name='Courier'>expr.c</font> into a string buffer, so both front ends show identical traces."))
s.append(table([
    ["Structure", "Definition", "Role"],
    ["Token", "type (number, variable, operator, '(' , ')'), op, num, name, pos", "one lexical item; pos is used for error carets"],
    ["TokenStack", "array of Token, capacity 50, top = -1 when empty", "operators and parentheses during conversion"],
    ["NumStack", "array of double, capacity 50, top = -1 when empty", "operand values during postfix evaluation"],
    ["Operations", "init, push, pop, peek, is_empty, is_full (ts_* and ns_*)", "push/pop/peek return ST_OK, ST_OVERFLOW or ST_UNDERFLOW; they never touch memory outside the array"],
], [2.6, 7.4, 7.4], mono_cols=(0,)))
s.append(Spacer(1, 4))
s.append(P("<b>Precedence and associativity.</b> + and - have precedence 1 and are left-associative; * and / have 2 (left); unary minus (internal symbol ~) has 3 (right); ^ has 4 (right). "
           "In infix-to-postfix, an incoming operator pops every stack operator of higher precedence, and of equal precedence when the incoming one is left-associative "
           "(so A-B-C becomes AB-C- while A^B^C becomes ABC^^)."))
s.append(P("<b>Parentheses.</b> '(' is pushed; ')' pops to the output until the matching '(' is found, then discards it. A ')' with nothing to match, or a '(' left on the stack at the end, "
           "is reported as mismatched parentheses."))
s.append(P("<b>Unary minus.</b> The tokenizer tracks whether an operand is expected: a '-' at the start, after '(' or after another operator becomes the unary operator ~ (a leading '+' is ignored). "
           "A prefix operator never pops anything when pushed, which gives A*-B = AB~* and A^-B = AB~^. Because ~ ranks below ^, -A^2 means -(A^2) = AB^~ evaluates to -9 for A=3, B=2."))
s.append(P("<b>Prefix.</b> The input is reversed with '(' and ')' swapped, converted with the mirrored associativity rule (pop on equal precedence when the incoming operator is right-associative), "
           "and the result is reversed. Letters and numbers print without spaces only when every token is one character (AB+C*DE/-); otherwise tokens are space-separated."))

s.append(KeepTogether([P("(b) Infix to postfix: (A + B) * C - D / E &rarr; <font name='Courier'>AB+C*DE/-</font>", H3),
    table([["#", "Token", "Action", "Stack (bottom to top)", "Output"]] + post_rows, [0.8, 1.5, 6.1, 3.8, 5.2], mono_cols=(1, 3, 4))]))
s.append(KeepTogether([P("(c) Infix to prefix: same expression &rarr; <font name='Courier'>-*+ABC/DE</font> (reversed input: E/D-C*(B+A))", H3),
    table([["#", "Token", "Action", "Stack (bottom to top)", "Output (reversed form)"]] + pre_rows, [0.8, 1.5, 6.1, 3.8, 5.2], mono_cols=(1, 3, 4))]))
s.append(P("(d) Evaluate postfix <font name='Courier'>8 4 2 * + 6 -</font> &rarr; <b>10</b>", H3))
s.append(table([["#", "Token", "Action", "Stack"]] + ev_rows, [0.8, 1.5, 9.1, 6.0], mono_cols=(1, 3)))

s.append(P("2. Complexity &amp; Edge-Case Analysis", H2))
s.append(table([
    ["Phase", "Time", "Space", "Reason"],
    ["Tokenization", "O(n)", "O(n)", "one left-to-right scan of the n characters; at most 256 tokens are stored"],
    ["Infix to postfix / prefix", "O(n)", "O(n)", "every token is pushed and popped at most once; the operator stack never exceeds 50 entries; prefix adds two O(n) reversals"],
    ["Postfix evaluation", "O(n)", "O(n)", "one pass; each operator does two pops and one push; the value stack is capped at 50"],
], [4.0, 1.5, 1.5, 10.4]))
s.append(Spacer(1, 4))
s.append(P("<b>Invalid expressions.</b> Before conversion the tokenizer validates the order of tokens (operand, operator, operand ...). Errors are returned in an <font name='Courier'>ExprError</font> "
           "(code, message, column) and never crash the program: invalid character, empty input, two operands in a row, two operators in a row, an operator at the end, empty parentheses '()', "
           "mismatched parentheses, and a variable without a value."))
s.append(P("<b>Stack underflow</b> is caught where a pop meets an empty stack: an operator with fewer than two operands (e.g. 5 +), unary minus with no operand, or ')' with no '(' to match. "
           "<b>Stack overflow</b> is caught by the push functions when all 50 slots are used (e.g. 51 nested '(' while converting, or 51 operands before an operator in postfix); the write is refused and "
           "the error names the limit. <b>Division by zero</b> is checked before every '/' during evaluation (8 / (4 - 4) and 8 4 4 - /): the program reports the operands and stops instead of "
           "producing inf. A postfix expression that ends with more than one value (5 5) is reported as a missing operator."))

s.append(P("3. Verification &amp; Build Instructions", H2))
s.append(code("bash setup_env.sh        # once (Ubuntu / WSL2): build-essential, libgtk-3-dev, pkg-config\nmake                     # builds all programs\n./converter_gui          # UI                 ./converter_cli            # console demo of parts a-e\n./converter_cli \"(A+B)*C-D/E\" \"A=5,B=3,C=2,D=8,E=4\"   # any expression\nmake test                # AddressSanitizer/UBSan build + ./converter_cli --selftest\n# manual: gcc -std=c11 -Wall -Wextra -Icommon \\\n#   task2_converter/converter_cli.c task2_converter/expr.c task2_converter/stack.c \\\n#   -o converter_cli -lm"))
s.append(P("Test results: conversions and evaluation (%s)" % ntests, H3))
s.append(table([["Infix / postfix input", "Postfix", "Prefix", "Value", "Status"]] + expr_rows, [4.6, 3.8, 3.8, 2.4, 2.0], mono_cols=(0, 1, 2)))
s.append(Spacer(1, 4))
s.append(table([["Invalid input", "Error reported", "Status"]] + err_rows, [5.6, 9.0, 2.0], mono_cols=(0,)))
s.append(P("Excerpt of the step-by-step stack trace (steps 1-8 of the postfix conversion)", H3))
excerpt = "\n".join(post_block.strip("\n").splitlines()[:16])
s.append(code(excerpt))
s.append(KeepTogether([P("User interface (Convert and Evaluate buttons, stack steps pane)", H3), image(os.path.join(DOCS, "task2_ui.png"), 12.5)]))
build(os.path.join(DOCS, "Task2_Report.pdf"), s, "DSA Task 2 - Infix to Postfix / Prefix Converter - Technical Report")
print("reports built")
