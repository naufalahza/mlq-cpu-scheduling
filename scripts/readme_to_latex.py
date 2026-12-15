#!/usr/bin/env python3
"""Convert a Markdown README file into an Overleaf-ready LaTeX (.tex) document."""

from __future__ import annotations

import argparse
import math
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

UNICODE_REPLACEMENTS: dict[str, str] = {
    "\u2192": r"$\rightarrow$",
    "\u2190": r"$\leftarrow$",
    "\u2194": r"$\leftrightarrow$",
    "\u2014": "---",
    "\u2013": "--",
    "\u201c": "``",
    "\u201d": "''",
    "\u2018": "`",
    "\u2019": "'",
    "\u2026": r"\ldots{}",
    "\u2264": r"$\le$",
    "\u2265": r"$\ge$",
    "\u2260": r"$\neq$",
    "\u00d7": r"$\times$",
    "\u00b1": r"$\pm$",
    "\u00b7": r"$\cdot$",
    "\u00a0": "~",
}

UNICODE_CODE_REPLACEMENTS: dict[str, str] = {
    "\u2192": "->",
    "\u2190": "<-",
    "\u2194": "<->",
    "\u2014": "---",
    "\u2013": "--",
    "\u201c": '"',
    "\u201d": '"',
    "\u2018": "'",
    "\u2019": "'",
    "\u2026": "...",
    "\u00a0": " ",
}

LISTINGS_LANG_MAP: dict[str, str] = {
    "c": "language=C",
    "cpp": "language=C++",
    "c++": "language=C++",
    "cxx": "language=C++",
    "hpp": "language=C++",
    "python": "language=Python",
    "py": "language=Python",
    "java": "language=Java",
    "sql": "language=SQL",
    "xml": "language=XML",
    "html": "language=HTML",
    "bash": "language=bash",
    "sh": "language=sh",
    "shell": "language=bash",
    "powershell": r"morecomment=[l]{\#}",
    "ps1": r"morecomment=[l]{\#}",
    "cmake": r"morecomment=[l]{\#}",
    "yaml": r"morecomment=[l]{\#}",
    "yml": r"morecomment=[l]{\#}",
    "toml": r"morecomment=[l]{\#}",
}

WIDE_VERBATIM_THRESHOLD = 95


def escape_latex_text(text: str) -> str:
    """Escape plain text for LaTeX while converting common Unicode punctuation."""
    out: list[str] = []
    for ch in text:
        if ch in UNICODE_REPLACEMENTS:
            out.append(UNICODE_REPLACEMENTS[ch])
        elif ch == "\\":
            out.append(r"\textbackslash{}")
        elif ch == "{":
            out.append(r"\{")
        elif ch == "}":
            out.append(r"\}")
        elif ch == "$":
            out.append(r"\$")
        elif ch == "&":
            out.append(r"\&")
        elif ch == "%":
            out.append(r"\%")
        elif ch == "#":
            out.append(r"\#")
        elif ch == "_":
            out.append(r"\_")
        elif ch == "~":
            out.append(r"\textasciitilde{}")
        elif ch == "^":
            out.append(r"\textasciicircum{}")
        else:
            out.append(ch)
    result = "".join(out)
    result = result.replace("<<", "<{}<").replace(">>", ">{}>")
    return result


def escape_latex_code(code: str) -> str:
    """Escape inline code for \\code{...}, allowing clean line breaks in tables."""
    for src, dst in UNICODE_CODE_REPLACEMENTS.items():
        code = code.replace(src, dst)

    out: list[str] = []
    i = 0
    n = len(code)
    while i < n:
        ch = code[i]
        if ch == "\\" :
            out.append(r"\textbackslash{}")
        elif ch == "{":
            out.append(r"\{")
        elif ch == "}":
            out.append(r"\}")
        elif ch == "$":
            out.append(r"\$")
        elif ch == "&":
            out.append(r"\&")
        elif ch == "%":
            out.append(r"\%")
        elif ch == "#":
            out.append(r"\#")
        elif ch == "_":
            out.append(r"\_\allowbreak{}")
        elif ch == "/":
            out.append(r"/\allowbreak{}")
        elif ch == "~":
            out.append(r"\textasciitilde{}")
        elif ch == "^":
            out.append(r"\textasciicircum{}")
        elif ch == ":" and i + 1 < n and code[i + 1] == ":":
            out.append(r"::\allowbreak{}")
            i += 1
        elif ch == "-" and i + 1 < n and code[i + 1] == "-":
            out.append("-{}-")
            i += 1
        elif ch == "<" and i + 1 < n and code[i + 1] == "<":
            out.append("<{}<")
            i += 1
        elif ch == ">" and i + 1 < n and code[i + 1] == ">":
            out.append(">{}>")
            i += 1
        else:
            out.append(ch)
        i += 1
    return "".join(out)


def escape_url(url: str) -> str:
    """Escape characters that break \\href arguments."""
    return url.replace("%", r"\%").replace("#", r"\#")


INLINE_TOKEN_RE = re.compile(
    r"(?P<code>`[^`]+`)"
    r"|(?P<math>(?<!\$)\$(?!\$)(?=\S).*?(?<=\S)\$(?!\$))"
    r"|(?P<br><br\s*/?>)"
    r"|(?P<link>\[(?P<link_text>(?:[^\[\]]|`[^`]+`)+)\]\((?P<link_url>[^)]+)\))"
    r"|(?P<url>https?://[^\s<>()]+)"
    r"|(?P<bolditalic>\*\*\*(?=\S)(.+?)(?<=\S)\*\*\*)"
    r"|(?P<bold>\*\*(?=\S)(.+?)(?<=\S)\*\*)"
    r"|(?P<italic>(?<!\*)\*(?!\*)(?=\S)([^*]+?)(?<=\S)\*(?!\*))",
    re.IGNORECASE,
)


def convert_inline(text: str, *, in_table: bool = False) -> str:
    """Convert inline Markdown syntax to LaTeX."""
    result: list[str] = []
    pos = 0

    for match in INLINE_TOKEN_RE.finditer(text):
        if match.start() > pos:
            result.append(escape_latex_text(text[pos : match.start()]))

        kind = match.lastgroup
        token = match.group(0)

        if kind == "code":
            inner = token[1:-1]
            result.append(rf"\code{{{escape_latex_code(inner)}}}")
        elif kind == "math":
            # Preserve LaTeX math verbatim
            result.append(token)
        elif kind == "br":
            result.append(r"\newline " if in_table else r"\\ ")
        elif kind == "link":
            link_text = match.group("link_text")
            link_url = match.group("link_url").strip()
            rendered_text = convert_inline(link_text, in_table=in_table)
            if link_url.startswith(("http://", "https://")):
                result.append(rf"\href{{{escape_url(link_url)}}}{{{rendered_text}}}")
            else:
                # Relative repository link: render label cleanly without broken local hyperlink
                result.append(rendered_text)
        elif kind == "url":
            trailing = ""
            url = token
            while url and url[-1] in ".,;:!?)":
                trailing = url[-1] + trailing
                url = url[:-1]
            result.append(rf"\url{{{url}}}" + escape_latex_text(trailing))
        elif kind == "bolditalic":
            inner = token[3:-3]
            result.append(rf"\textbf{{\textit{{{convert_inline(inner, in_table=in_table)}}}}}")
        elif kind == "bold":
            inner = token[2:-2]
            result.append(rf"\textbf{{{convert_inline(inner, in_table=in_table)}}}")
        elif kind == "italic":
            inner = token[1:-1]
            result.append(rf"\textit{{{convert_inline(inner, in_table=in_table)}}}")
        else:
            result.append(escape_latex_text(token))

        pos = match.end()

    if pos < len(text):
        result.append(escape_latex_text(text[pos:]))

    return "".join(result)


def strip_markdown_for_width(cell: str) -> int:
    """Estimate visual character width of a Markdown table cell (max across <br> lines)."""
    parts = re.split(r"<br\s*/?>", cell, flags=re.IGNORECASE)
    max_len = 0
    for part in parts:
        cleaned = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", part)
        cleaned = cleaned.replace("`", "").replace("**", "").replace("*", "")
        cleaned = re.sub(r"\\mathcal\{([^}]+)\}", r"\1", cleaned)
        cleaned = cleaned.replace("$", "")
        max_len = max(max_len, len(cleaned.strip()))
    return max_len


def split_table_row(line: str) -> list[str]:
    """Split a GFM pipe-table row into cell strings."""
    stripped = line.strip()
    if stripped.startswith("|"):
        stripped = stripped[1:]
    if stripped.endswith("|"):
        stripped = stripped[:-1]
    return [cell.strip() for cell in stripped.split("|")]


def is_table_separator(line: str) -> bool:
    """Return True if line is a GFM table alignment separator."""
    stripped = line.strip()
    if "|" not in stripped:
        return False
    cells = split_table_row(stripped)
    return bool(cells) and all(re.fullmatch(r":?-{3,}:?", c) for c in cells)


def parse_alignments(sep_line: str) -> list[str]:
    """Parse column alignments ('l', 'c', 'r') from a GFM separator line."""
    aligns: list[str] = []
    for cell in split_table_row(sep_line):
        left = cell.startswith(":")
        right = cell.endswith(":")
        if left and right:
            aligns.append("c")
        elif right:
            aligns.append("r")
        else:
            aligns.append("l")
    return aligns


def build_xltabular_colspec(
    headers: list[str], rows: list[list[str]], aligns: list[str]
) -> str:
    """Compute balanced xltabular column specifications that always fit \\textwidth."""
    ncols = len(headers)
    max_widths = [strip_markdown_for_width(headers[j]) for j in range(ncols)]
    has_br = [bool(re.search(r"<br\s*/?>", headers[j], re.IGNORECASE)) for j in range(ncols)]

    for row in rows:
        for j in range(min(ncols, len(row))):
            max_widths[j] = max(max_widths[j], strip_markdown_for_width(row[j]))
            if re.search(r"<br\s*/?>", row[j], re.IGNORECASE):
                has_br[j] = True

    compact: list[bool] = []
    for j in range(ncols):
        if has_br[j]:
            compact.append(False)
        elif aligns[j] == "r" and max_widths[j] <= 34:
            compact.append(True)
        elif max_widths[j] <= 18:
            compact.append(True)
        else:
            compact.append(False)

    # Ensure at least one X column so xltabular spans \textwidth cleanly
    if all(compact):
        widest = max(range(ncols), key=lambda idx: max_widths[idx])
        compact[widest] = False

    wide_indices = [j for j, is_c in enumerate(compact) if not is_c]
    num_wide = len(wide_indices)

    raw_weights = {j: math.sqrt(max(max_widths[j], 10)) for j in wide_indices}
    total_raw = sum(raw_weights.values())
    # In tabularx/xltabular, coefficients of \hsize across all X columns must sum to num_wide
    weights = {j: (raw_weights[j] / total_raw) * num_wide for j in wide_indices}

    # Normalize rounding so the sum equals num_wide exactly to 2 decimal places
    rounded = {j: round(weights[j], 2) for j in wide_indices}
    diff = round(num_wide - sum(rounded.values()), 2)
    if wide_indices and diff != 0:
        rounded[wide_indices[-1]] = round(rounded[wide_indices[-1]] + diff, 2)

    specs: list[str] = []
    for j in range(ncols):
        if compact[j]:
            specs.append(aligns[j])
        else:
            align_cmd = {
                "l": r"\raggedright",
                "r": r"\raggedleft",
                "c": r"\centering",
            }[aligns[j]]
            if num_wide == 1:
                specs.append(rf">{{{align_cmd}\arraybackslash}}X")
            else:
                specs.append(
                    rf">{{\hsize={rounded[j]:.2f}\hsize{align_cmd}\arraybackslash}}X"
                )
    return " ".join(specs)


@dataclass
class ConverterState:
    title: str | None = None
    uses_svg: bool = False
    wide_verbatim_counter: int = 0
    body_blocks: list[str] = field(default_factory=list)


HEADING_RE = re.compile(r"^(#{1,6})\s+(.*)$")
HR_RE = re.compile(r"^\s*(?:[-*_]\s*){3,}$")
FENCE_RE = re.compile(r"^```([a-zA-Z0-9_+-]*)\s*$")
IMAGE_RE = re.compile(r"^!\[([^\]]*)\]\(([^)]+)\)\s*$")
LIST_ITEM_RE = re.compile(r"^(\s*)([*+-]|\d+\.)\s+(.*)$")


def convert_markdown_body(markdown_text: str) -> ConverterState:
    """Parse Markdown lines and emit LaTeX body blocks."""
    lines = markdown_text.splitlines()
    state = ConverterState()
    i = 0
    n = len(lines)

    while i < n:
        line = lines[i]
        stripped = line.strip()

        # Blank line
        if not stripped:
            i += 1
            continue

        # Fenced code block
        fence_match = FENCE_RE.match(stripped)
        if fence_match:
            lang = fence_match.group(1).strip().lower()
            code_lines: list[str] = []
            i += 1
            while i < n and not lines[i].strip().startswith("```"):
                code_lines.append(lines[i])
                i += 1
            if i < n:
                i += 1  # consume closing ```

            # Sanitize non-ASCII inside code blocks for pdfLaTeX
            sanitized_lines = []
            for cl in code_lines:
                for src, dst in UNICODE_CODE_REPLACEMENTS.items():
                    cl = cl.replace(src, dst)
                sanitized_lines.append(cl)

            max_line_len = max((len(cl) for cl in sanitized_lines), default=0)
            code_content = "\n".join(sanitized_lines)

            if max_line_len > WIDE_VERBATIM_THRESHOLD and lang in ("", "text", "plaintext"):
                state.wide_verbatim_counter += 1
                vname = f"WideVerbatim{state.wide_verbatim_counter}"
                block = "\n".join(
                    [
                        rf"\begin{{SaveVerbatim}}[fontsize=\footnotesize]{{{vname}}}",
                        code_content,
                        r"\end{SaveVerbatim}",
                        r"\begin{center}",
                        rf"\fcolorbox{{codeborder}}{{codebg}}{{\adjustbox{{max width=\dimexpr\textwidth-2\fboxsep-2\fboxrule\relax}}{{\BUseVerbatim{{{vname}}}}}}}",
                        r"\end{center}",
                    ]
                )
            else:
                opts = LISTINGS_LANG_MAP.get(lang, "")
                opt_str = f"[{opts}]" if opts else ""
                block = "\n".join(
                    [
                        rf"\begin{{lstlisting}}{opt_str}",
                        code_content,
                        r"\end{lstlisting}",
                    ]
                )
            state.body_blocks.append(block)
            continue

        # Display math block $$...$$
        if stripped.startswith("$$"):
            math_lines = [stripped]
            if stripped == "$$" or not stripped.endswith("$$") or len(stripped) == 2:
                i += 1
                while i < n:
                    math_lines.append(lines[i])
                    if lines[i].strip().endswith("$$"):
                        i += 1
                        break
                    i += 1
            else:
                i += 1
            raw_math = "\n".join(math_lines).strip()
            inner = raw_math[2:-2].strip()
            state.body_blocks.append(f"\\[\n{inner}\n\\]")
            continue

        # Heading
        heading_match = HEADING_RE.match(stripped)
        if heading_match:
            level = len(heading_match.group(1))
            raw_heading = heading_match.group(2).strip()
            rendered_heading = convert_inline(raw_heading)
            if level == 1 and state.title is None:
                state.title = rendered_heading
            elif level == 1:
                state.body_blocks.append(
                    r"\phantomsection"
                    + "\n"
                    + rf"\section*{{{rendered_heading}}}"
                    + "\n"
                    + rf"\addcontentsline{{toc}}{{section}}{{{rendered_heading}}}"
                )
            elif level == 2:
                state.body_blocks.append(
                    r"\phantomsection"
                    + "\n"
                    + rf"\section*{{{rendered_heading}}}"
                    + "\n"
                    + rf"\addcontentsline{{toc}}{{section}}{{{rendered_heading}}}"
                )
            elif level == 3:
                state.body_blocks.append(
                    r"\phantomsection"
                    + "\n"
                    + rf"\subsection*{{{rendered_heading}}}"
                    + "\n"
                    + rf"\addcontentsline{{toc}}{{subsection}}{{{rendered_heading}}}"
                )
            elif level == 4:
                state.body_blocks.append(rf"\subsubsection*{{{rendered_heading}}}")
            else:
                state.body_blocks.append(rf"\paragraph{{{rendered_heading}}}")
            i += 1
            continue

        # Horizontal rule
        if HR_RE.match(stripped):
            state.body_blocks.append(
                r"\vspace{0.3em}\noindent\textcolor{codeborder}{\rule{\linewidth}{0.5pt}}\vspace{0.3em}"
            )
            i += 1
            continue

        # Standalone image (one or more consecutive images)
        img_match = IMAGE_RE.match(stripped)
        if img_match:
            alt = img_match.group(1).strip()
            img_path = img_match.group(2).strip().replace("\\", "/")
            caption = convert_inline(alt) if alt else ""
            if img_path.lower().endswith(".svg"):
                state.uses_svg = True
                no_ext = img_path[:-4]
                graphic_cmd = rf"\includesvg[width=0.95\linewidth]{{{no_ext}}}"
            else:
                graphic_cmd = rf"\includegraphics[width=0.95\linewidth]{{{img_path}}}"
            fig_lines = [
                r"\begin{figure}[H]",
                r"\centering",
                graphic_cmd,
            ]
            if caption:
                fig_lines.append(rf"\caption{{{caption}}}")
            fig_lines.append(r"\end{figure}")
            state.body_blocks.append("\n".join(fig_lines))
            i += 1
            continue

        # GFM Table
        if "|" in line and i + 1 < n and is_table_separator(lines[i + 1]):
            headers = split_table_row(line)
            aligns = parse_alignments(lines[i + 1])
            i += 2
            rows: list[list[str]] = []
            while i < n and lines[i].strip() and "|" in lines[i]:
                rows.append(split_table_row(lines[i]))
                i += 1

            ncols = len(headers)
            while len(aligns) < ncols:
                aligns.append("l")
            colspec = build_xltabular_colspec(headers, rows, aligns[:ncols])

            header_row = " & ".join(
                rf"\textbf{{{convert_inline(h, in_table=True)}}}" for h in headers
            )
            table_lines = [
                r"{",
                r"\small",
                r"\renewcommand{\arraystretch}{1.25}",
                rf"\begin{{xltabular}}{{\textwidth}}{{{colspec}}}",
                r"\toprule",
                header_row + r" \\",
                r"\midrule",
                r"\endfirsthead",
                r"\toprule",
                header_row + r" \\",
                r"\midrule",
                r"\endhead",
                r"\midrule",
                rf"\multicolumn{{{ncols}}}{{r}}{{\footnotesize\textit{{Berlanjut ke halaman berikutnya\ldots}}}} \\",
                r"\endfoot",
                r"\bottomrule",
                r"\endlastfoot",
            ]
            for row in rows:
                padded = row + [""] * (ncols - len(row))
                rendered_cells = [
                    convert_inline(cell, in_table=True) for cell in padded[:ncols]
                ]
                table_lines.append(" & ".join(rendered_cells) + r" \\")
            table_lines.extend(
                [
                    r"\end{xltabular}",
                    r"}",
                ]
            )
            state.body_blocks.append("\n".join(table_lines))
            continue

        # Blockquote
        if stripped.startswith(">"):
            quote_lines: list[str] = []
            while i < n and lines[i].strip().startswith(">"):
                quote_lines.append(re.sub(r"^>\s?", "", lines[i].strip()))
                i += 1
            quote_text = " ".join(quote_lines)
            state.body_blocks.append(
                "\\begin{quote}\n" + convert_inline(quote_text) + "\n\\end{quote}"
            )
            continue

        # Lists (ordered & unordered, with nested levels and wrapped lines)
        list_match = LIST_ITEM_RE.match(line)
        if list_match:
            list_lines: list[str] = []
            stack: list[tuple[int, str]] = []  # (indent, env_name)

            while i < n:
                cur = lines[i]
                cur_stripped = cur.strip()
                if not cur_stripped:
                    break
                if (
                    FENCE_RE.match(cur_stripped)
                    or HEADING_RE.match(cur_stripped)
                    or HR_RE.match(cur_stripped)
                ):
                    break

                m = LIST_ITEM_RE.match(cur)
                if m:
                    indent = len(m.group(1).expandtabs(4))
                    marker = m.group(2)
                    env = "enumerate" if marker[0].isdigit() else "itemize"
                    item_text = m.group(3).strip()

                    # Collect wrapped continuation lines belonging to this item
                    i += 1
                    while i < n:
                        nxt = lines[i]
                        nxt_stripped = nxt.strip()
                        if not nxt_stripped:
                            break
                        if (
                            LIST_ITEM_RE.match(nxt)
                            or FENCE_RE.match(nxt_stripped)
                            or HEADING_RE.match(nxt_stripped)
                            or HR_RE.match(nxt_stripped)
                            or IMAGE_RE.match(nxt_stripped)
                        ):
                            break
                        if "|" in nxt and i + 1 < n and is_table_separator(lines[i + 1]):
                            break
                        if item_text.endswith("("):
                            item_text += nxt_stripped
                        else:
                            item_text += " " + nxt_stripped
                        i += 1

                    # Adjust nesting stack
                    while stack and indent < stack[-1][0]:
                        _, closing_env = stack.pop()
                        list_lines.append(rf"\end{{{closing_env}}}")

                    if not stack or indent > stack[-1][0]:
                        stack.append((indent, env))
                        list_lines.append(rf"\begin{{{env}}}")
                    elif stack[-1][1] != env:
                        _, closing_env = stack.pop()
                        list_lines.append(rf"\end{{{closing_env}}}")
                        stack.append((indent, env))
                        list_lines.append(rf"\begin{{{env}}}")

                    list_lines.append(rf"  \item {convert_inline(item_text)}")
                else:
                    break

            while stack:
                _, closing_env = stack.pop()
                list_lines.append(rf"\end{{{closing_env}}}")

            state.body_blocks.append("\n".join(list_lines))
            continue

        # Regular paragraph
        para_lines: list[str] = []
        while i < n:
            cur = lines[i]
            cur_stripped = cur.strip()
            if not cur_stripped:
                break
            if (
                FENCE_RE.match(cur_stripped)
                or HEADING_RE.match(cur_stripped)
                or HR_RE.match(cur_stripped)
                or IMAGE_RE.match(cur_stripped)
                or LIST_ITEM_RE.match(cur)
                or cur_stripped.startswith(">")
                or cur_stripped.startswith("$$")
            ):
                break
            if "|" in cur and i + 1 < n and is_table_separator(lines[i + 1]):
                break
            para_lines.append(cur_stripped)
            i += 1

        if para_lines:
            state.body_blocks.append(convert_inline(" ".join(para_lines)))

    return state


def render_latex_document(
    state: ConverterState,
    *,
    author: str = "",
    date: str = "",
    include_toc: bool = False,
) -> str:
    """Assemble a complete Overleaf-ready LaTeX document."""
    svg_pkg = (
        r"\usepackage[inkscapelatex=false]{svg}" + "\n" if state.uses_svg else ""
    )

    title_str = state.title or "Document"
    author_line = rf"\author{{{escape_latex_text(author)}}}" if author else r"\author{}"
    date_line = rf"\date{{{escape_latex_text(date)}}}" if date else r"\date{}"
    toc_block = "\\tableofcontents\n\\vspace{1em}\n" if include_toc else ""

    preamble = rf"""\documentclass[11pt,a4paper]{{article}}

% Encoding & Fonts (Overleaf pdfLaTeX compatible)
\usepackage[utf8]{{inputenc}}
\usepackage[T1]{{fontenc}}
\usepackage{{tgcursor}}
\usepackage{{tgtermes}}

% Page layout & typography
\usepackage[margin=2.2cm]{{geometry}}
\usepackage{{microtype}}
\usepackage{{parskip}}

% Colors (load before graphics/svg/hyperref)
\usepackage{{xcolor}}

% Math
\usepackage{{amsmath}}
\usepackage{{amssymb}}

% Graphics & Tables
\usepackage{{graphicx}}
\usepackage{{float}}
{svg_pkg}\usepackage{{adjustbox}}
\usepackage{{booktabs}}
\usepackage{{array}}
\usepackage{{xltabular}}

% Lists
\usepackage{{enumitem}}
\setlist{{leftmargin=*, itemsep=2pt, topsep=4pt}}

% Code blocks
\usepackage{{listings}}
\usepackage{{fancyvrb}}

% Links & URLs
\usepackage{{xurl}}
\usepackage[colorlinks=true,linkcolor=blue!60!black,urlcolor=blue!60!black,citecolor=blue!60!black]{{hyperref}}

\definecolor{{codebg}}{{HTML}}{{F6F8FA}}
\definecolor{{codeborder}}{{HTML}}{{D0D7DE}}
\definecolor{{codecomment}}{{HTML}}{{57606A}}

\DeclareRobustCommand{{\code}}[1]{{\texttt{{\small #1}}}}
\pdfstringdefDisableCommands{{\def\code#1{{#1}}\def\allowbreak{{}}}}

\lstset{{
  backgroundcolor=\color{{codebg}},
  frame=single,
  rulecolor=\color{{codeborder}},
  framesep=6pt,
  xleftmargin=6pt,
  xrightmargin=6pt,
  basicstyle=\ttfamily\footnotesize,
  commentstyle=\color{{codecomment}}\itshape,
  breaklines=true,
  breakatwhitespace=false,
  columns=fullflexible,
  keepspaces=true,
  showstringspaces=false,
  tabsize=4
}}

\title{{\textbf{{{title_str}}}}}
{author_line}
{date_line}

\begin{{document}}
\maketitle
{toc_block}"""

    body = "\n\n".join(state.body_blocks)
    return f"{preamble}\n{body}\n\n\\end{{document}}\n"


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Convert a Markdown README file to an Overleaf-ready LaTeX (.tex) file."
    )
    parser.add_argument(
        "-i",
        "--input",
        type=Path,
        default=Path("README.md"),
        help="Path ke file Markdown input (default: README.md)",
    )
    parser.add_argument(
        "-o",
        "--output",
        type=Path,
        default=Path("README.tex"),
        help="Path ke file LaTeX output (default: README.tex)",
    )
    parser.add_argument(
        "--author",
        type=str,
        default="",
        help="Nama penulis opsional untuk \\author{...}",
    )
    parser.add_argument(
        "--date",
        type=str,
        default="",
        help="Tanggal opsional untuk \\date{...} (kosong = tanpa tanggal)",
    )
    parser.add_argument(
        "--toc",
        action="store_true",
        help="Sertakan daftar isi (\\tableofcontents)",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    if not args.input.exists():
        print(f"Error: File input tidak ditemukan: {args.input}", file=sys.stderr)
        return 1

    md_content = args.input.read_text(encoding="utf-8")
    state = convert_markdown_body(md_content)
    tex_content = render_latex_document(
        state,
        author=args.author,
        date=args.date,
        include_toc=args.toc,
    )

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(tex_content, encoding="utf-8", newline="\n")
    print(f"Berhasil mengonversi {args.input} -> {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
