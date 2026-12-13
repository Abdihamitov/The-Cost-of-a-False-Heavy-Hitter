#!/usr/bin/env python3
import re
from pathlib import Path

import numpy as np
import pandas as pd
from docx import Document
from docx.enum.section import WD_SECTION
from docx.enum.table import WD_ALIGN_VERTICAL, WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK, WD_LINE_SPACING
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Inches, Pt, RGBColor

PAPER_DIR = Path(__file__).resolve().parent
ROOT = PAPER_DIR.parent
RESULTS = ROOT / "artifact" / "results"
SOURCE = PAPER_DIR / "paper.md"
OUT_DOCX = PAPER_DIR / "Framing_the_Innocent.docx"
OUT_PDF = PAPER_DIR / "Framing_the_Innocent.pdf"

BODY_FONT = "Times New Roman"
MONO_FONT = "Consolas"

df = pd.read_csv(RESULTS / "runs.csv")
df["rho"] = df["rho"].astype(float)
crit = pd.read_csv(RESULTS / "critical.csv")
base = pd.read_csv(RESULTS / "table_baseline.csv").set_index("defense")
a2 = pd.read_csv(RESULTS / "table_a2_2pct.csv").set_index("defense")
ev5 = pd.read_csv(RESULTS / "table_evict_5pct.csv").set_index("defense")
paired = pd.read_csv(RESULTS / "paired.csv")


def set_cell_border(cell, edge, sz="8", color="000000"):
    tcPr = cell._tc.get_or_add_tcPr()
    borders = tcPr.find(qn("w:tcBorders"))
    if borders is None:
        borders = OxmlElement("w:tcBorders")
        tcPr.append(borders)
    el = OxmlElement(f"w:{edge}")
    el.set(qn("w:val"), "single")
    el.set(qn("w:sz"), sz)
    el.set(qn("w:space"), "0")
    el.set(qn("w:color"), color)
    borders.append(el)


def shade_cell(cell, fill):
    tcPr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), fill)
    tcPr.append(shd)


def set_table_borders(table):
    tblPr = table._tbl.tblPr
    borders = OxmlElement("w:tblBorders")
    for edge in ("top", "left", "bottom", "right", "insideH", "insideV"):
        el = OxmlElement(f"w:{edge}")
        if edge in ("top", "bottom"):
            el.set(qn("w:val"), "single")
            el.set(qn("w:sz"), "10")
            el.set(qn("w:space"), "0")
            el.set(qn("w:color"), "000000")
        else:
            el.set(qn("w:val"), "nil")
        borders.append(el)
    tblPr.append(borders)
    mar = OxmlElement("w:tblCellMar")
    for side, val in (("top", 30), ("bottom", 30), ("left", 70), ("right", 70)):
        el = OxmlElement(f"w:{side}")
        el.set(qn("w:w"), str(val))
        el.set(qn("w:type"), "dxa")
        mar.append(el)
    tblPr.append(mar)


def add_runs(paragraph, text, size=None, font=BODY_FONT, bold=False, italic=False):
    parts = re.split(r"(~[^~]+~|\*\*[^*]+\*\*)", text)
    for part in parts:
        if not part:
            continue
        if part.startswith("~") and part.endswith("~") and len(part) > 2:
            run = paragraph.add_run(part[1:-1])
            run.font.subscript = True
        elif part.startswith("**") and part.endswith("**") and len(part) > 4:
            run = paragraph.add_run(part[2:-2])
            run.font.bold = True
        else:
            run = paragraph.add_run(part)
        run.font.name = font
        run._element.rPr.rFonts.set(qn("w:eastAsia"), font)
        if size:
            run.font.size = Pt(size)
        if bold:
            run.font.bold = True
        if italic:
            run.font.italic = True


def add_body(text):
    p = doc.add_paragraph()
    p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
    p.paragraph_format.first_line_indent = Cm(0.0)
    p.paragraph_format.space_after = Pt(6)
    p.paragraph_format.line_spacing = 1.15
    add_runs(p, text, size=10.5)
    return p


def add_heading1(text):
    p = doc.add_paragraph(style="Heading 1")
    p.paragraph_format.space_before = Pt(14)
    p.paragraph_format.space_after = Pt(6)
    p.paragraph_format.keep_with_next = True
    add_runs(p, text, size=13.5, bold=True)
    return p


def add_heading2(text):
    p = doc.add_paragraph(style="Heading 2")
    p.paragraph_format.space_before = Pt(10)
    p.paragraph_format.space_after = Pt(4)
    p.paragraph_format.keep_with_next = True
    add_runs(p, text, size=11, bold=True, italic=True)
    return p


def add_bullet(text):
    p = doc.add_paragraph(style="List Bullet")
    p.paragraph_format.space_after = Pt(2)
    p.paragraph_format.line_spacing = 1.12
    p.paragraph_format.left_indent = Cm(0.8)
    add_runs(p, text, size=10.5)


def add_caption(text, above=False):
    p = doc.add_paragraph()
    p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(8 if above else 3)
    p.paragraph_format.space_after = Pt(3 if above else 10)
    p.paragraph_format.line_spacing = 1.0
    p.paragraph_format.keep_with_next = above
    m = re.match(r"((?:Table|Figure) \d+\.)\s*(.*)", text)
    if m:
        add_runs(p, m.group(1), size=8.8, bold=True)
        p.add_run(" ")
        add_runs(p, m.group(2), size=8.8)
    else:
        add_runs(p, text, size=8.8)
    return p


def add_figure(path, width_in, caption):
    p = doc.add_paragraph()
    p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(8)
    p.paragraph_format.space_after = Pt(2)
    p.paragraph_format.keep_with_next = True
    run = p.add_run()
    run.add_picture(str(PAPER_DIR / path), width=Inches(min(width_in, 6.2)))
    add_caption(caption, above=False)


def set_col_widths(table, widths_cm):
    total = sum(widths_cm)
    tbl = table._tbl
    grid = tbl.tblGrid
    for i, w in enumerate(widths_cm):
        grid.gridCol_lst[i].set(qn("w:w"), str(int(w * 567)))
    tblPr = tbl.tblPr
    tblW = tblPr.find(qn("w:tblW"))
    if tblW is None:
        tblW = OxmlElement("w:tblW")
        tblPr.append(tblW)
    tblW.set(qn("w:type"), "dxa")
    tblW.set(qn("w:w"), str(int(total * 567)))
    layout = OxmlElement("w:tblLayout")
    layout.set(qn("w:type"), "fixed")
    tblPr.append(layout)
    for row in table.rows:
        for i, cell in enumerate(row.cells):
            cell.width = Cm(widths_cm[i])


def add_table(headers, rows, widths_cm, caption, align="first", note=None):
    add_caption(caption, above=True)
    table = doc.add_table(rows=1, cols=len(headers))
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    table.autofit = False
    set_table_borders(table)
    hdr = table.rows[0].cells
    for i, h in enumerate(headers):
        hdr[i].text = ""
        p = hdr[i].paragraphs[0]
        p.paragraph_format.space_after = Pt(1)
        p.paragraph_format.line_spacing = 1.0
        if align == "all_left":
            p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.LEFT
        elif align == "mixed2":
            p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.LEFT if i in (0, 2) else WD_ALIGN_PARAGRAPH.CENTER
        else:
            p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.LEFT if i == 0 else WD_ALIGN_PARAGRAPH.CENTER
        add_runs(p, h, size=8.4, bold=True)
        shade_cell(hdr[i], "F2F2F2")
        set_cell_border(hdr[i], "bottom", sz="8")
        hdr[i].vertical_alignment = WD_ALIGN_VERTICAL.CENTER
    for r in rows:
        cells = table.add_row().cells
        for i, val in enumerate(r):
            cells[i].text = ""
            p = cells[i].paragraphs[0]
            p.paragraph_format.space_after = Pt(0)
            p.paragraph_format.line_spacing = 1.0
            if align == "all_left":
                p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.LEFT
            elif align == "mixed2":
                p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.LEFT if i in (0, 2) else WD_ALIGN_PARAGRAPH.CENTER
            else:
                p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.LEFT if i == 0 else WD_ALIGN_PARAGRAPH.CENTER
            add_runs(p, str(val), size=8.4)
            cells[i].vertical_alignment = WD_ALIGN_VERTICAL.CENTER
    set_col_widths(table, widths_cm)
    trPr = table.rows[0]._tr.get_or_add_trPr()
    th = OxmlElement("w:tblHeader")
    th.set(qn("w:val"), "true")
    trPr.append(th)
    if note:
        p = doc.add_paragraph()
        p.paragraph_format.space_before = Pt(2)
        p.paragraph_format.space_after = Pt(8)
        p.paragraph_format.line_spacing = 1.0
        add_runs(p, note, size=8.0, italic=True)
    else:
        p = doc.add_paragraph()
        p.paragraph_format.space_after = Pt(4)
        p.paragraph_format.line_spacing = 0.7


def fmt(x, digits=2):
    return f"{x:.{digits}f}"


def crit_str(defense, attack):
    row = crit[(crit.defense == defense) & (crit.attack == attack)].iloc[0]
    if int(row.censored) > 0:
        return ">10"
    return fmt(row.rho_star * 100, 2)


def mean_at(defense, attack, rho, col):
    x = df[(df.defense == defense) & (df.attack == attack) & np.isclose(df.rho, rho)]
    return x[col].mean()


def table_axis():
    return (
        ["Axis", "Adversary access", "Representative work", "Typical metric"],
        [
            ["A. Adaptive queries", "Can query the sketch and observe estimates; learns or steers the hash randomness",
             "Markelon et al. [19]; Ristache and Onak [20]; Cohen et al. [23]; Ben-Eliezer et al. [21]",
             "Estimation error, query complexity"],
            ["B. Injection", "Sends packets with chosen keys; no query access",
             "Siamese Counter [24] for small counters; this work for standard CMS and CU",
             "Detection quality vs packet budget, memory, throughput"],
        ],
        [2.6, 4.6, 6.0, 3.0],
    )


def table_params():
    return (
        ["Parameter", "Value", "Note"],
        [
            ["Window size N", "2,000,000 packets", "One detection window"],
            ["Key universe U", "1,000,000 keys", "Zipf exponent α = 1.0"],
            ["Sketch width w", "65,536 counters", "One megabyte at 32 bits and d = 4"],
            ["Sketch depth d", "4", "8 for the 8x defense"],
            ["Threshold T", "2,000 packets", "φ = 0.001"],
            ["Top-k", "50 keys", "69 true heavy hitters on average"],
            ["Protected keys", "5", "3 quiet, 2 borderline"],
            ["Injection budgets", "0, 0.25, 0.5, 1, 1.5, 2, 3, 5, 10 percent", "9 grid points"],
            ["Seeds", "16", "Independent Zipf samples"],
            ["Hash family", "splitmix64 with per-row seeds", "White-box; the keyed defense reseeds per window"],
            ["Platform", "C++20, one core of a 6-core desktop", "No GPU or hardware sketch"],
        ],
        [4.2, 6.0, 6.0],
    )


def table_hypotheses():
    return (
        ["H", "Hypothesis", "Prediction"],
        [
            ["H1", "Targeted aliasing is much more efficient than spraying",
             "FSR ≥ 0.9 at ρ ≤ 1 percent for A1; spray fails at 20 percent; gap ≥ 20x"],
            ["H2", "Conservative update raises the price of framing",
             "Critical budget at least 2x; update cost 1.5-2x"],
            ["H3", "Keyed hashing neutralizes targeted aliasing",
             "FSR near 0 at ρ ≤ 5 percent; no memory cost"],
            ["H4", "Verification restores precision",
             "Precision near 1 under A1 to A3; fails under source spoofing"],
            ["H5", "Monotonicity dictates the attack channel",
             "CMS and CU recall 1; CountSketch cheap under-estimation; HeavyKeeper exponential cost for large elephants"],
            ["H6", "Top-k is more attackable than the threshold rule",
             "Eviction rises with ρ while threshold recall stays 1"],
            ["H7", "Source spoofing is outside the sketch layer",
             "Every defense fails when the victim address is spoofable"],
        ],
        [1.0, 6.4, 8.8],
    )


def table_baseline():
    rows = []
    labels = {
        "cms": "CMS", "cms_cu": "CMS-CU", "count_sketch": "CountSketch",
        "heavykeeper": "HeavyKeeper", "cms_keyed": "CMS keyed", "cms_verify": "CMS verify",
        "cms_cu_verify": "CMS-CU verify", "cms_8x": "CMS 8x", "exact": "Exact",
    }
    order = ["cms", "cms_cu", "count_sketch", "heavykeeper", "cms_keyed", "cms_verify",
             "cms_cu_verify", "cms_8x", "exact"]
    for d in order:
        b = base.loc[d]
        mem = b["mem"] / 1e6
        if d in ("cms_verify", "cms_keyed"):
            mpps = base.loc["cms", "update_mpps"]
        elif d == "cms_cu_verify":
            mpps = base.loc["cms_cu", "update_mpps"]
        elif d == "exact":
            mpps = "n/a"
        else:
            mpps = b["update_mpps"]
        rows.append([labels[d], fmt(b["precision"], 3), fmt(b["recall"], 3),
                     fmt(b["topk_recall"], 3), fmt(mem, 2),
                     fmt(mpps, 0) if mpps != "n/a" else "n/a"])
    return (["Defense", "Precision", "Recall", "Top-50 recall", "Memory (MB)", "Mpps"],
            rows, [3.2, 2.2, 2.0, 2.6, 2.6, 2.4])


def table_attacks():
    rows = []
    for label, attack in (("A0 spray", "A0_spray"), ("A1 loud framing", "A1_loud"),
                          ("A2 stealth framing", "A2_stealth"), ("A3 source spoofing", "A3_source_spoof")):
        vis = mean_at("cms", attack, 0.02, "alias_vis") if attack != "A3_source_spoof" else float("nan")
        rows.append([label, crit_str("cms", attack),
                     fmt(mean_at("cms", attack, 0.02, "fsr"), 3),
                     fmt(mean_at("cms", attack, 0.10, "fsr"), 3),
                     fmt(vis, 0) if not np.isnan(vis) else "n/a"])
    return (["Attack", "ρ* (%)", "FSR at 2%", "FSR at 10%", "Visibility at 2%"],
            rows, [4.2, 3.0, 3.0, 3.2, 3.0])


def table_defenses():
    rows = []
    order = [("cms", "CMS"), ("cms_cu", "CMS-CU"), ("count_sketch", "CountSketch"),
             ("heavykeeper", "HeavyKeeper"), ("cms_keyed", "CMS keyed"),
             ("cms_verify", "CMS verify"), ("cms_cu_verify", "CMS-CU verify"),
             ("cms_8x", "CMS 8x"), ("exact", "Exact")]
    for d, label in order:
        ev = ev5.loc[d, "evict"]
        rows.append([label, crit_str(d, "A1_loud"), crit_str(d, "A2_stealth"),
                     crit_str(d, "A3_source_spoof"),
                     fmt(a2.loc[d, "fsr"], 3), fmt(a2.loc[d, "precision"], 3),
                     fmt(ev, 3)])
    return (["Defense", "ρ* A1", "ρ* A2", "ρ* A3", "FSR A2 2%", "Prec. A2 2%", "Evict A2 5%"],
            rows, [3.0, 2.2, 2.2, 2.2, 2.4, 2.4, 2.4])


def table_paired():
    label_map = {
        ("A2_stealth", "cms", "cms_verify", "evict"): "CMS minus verify, A2, 5% eviction",
        ("A2_stealth", "cms", "cms_cu", "evict"): "CMS minus CU, A2, 5% eviction",
        ("A2_stealth", "cms", "cms_keyed", "evict"): "CMS minus keyed, A2, 5% eviction",
        ("A2_stealth", "cms", "cms_8x", "evict"): "CMS minus 8x, A2, 5% eviction",
        ("A1_loud", "cms", "cms_verify", "evict"): "CMS minus verify, A1, 5% eviction",
        ("A1_loud", "cms", "cms_keyed", "fsr"): "CMS minus keyed, A1, 5% FSR",
    }
    rows = []
    for _, r in paired.iterrows():
        key = (r["attack"], r["a"], r["b"], r["metric"])
        rows.append([label_map.get(key, key[0]), fmt(r["diff"], 3),
                     f"[{fmt(r['lo'], 3)}, {fmt(r['hi'], 3)}]",
                     "<0.001" if r["p_boot"] < 0.001 else fmt(r["p_boot"], 3)])
    return (["Paired comparison", "Difference", "95% CI", "p"], rows, [6.6, 2.4, 4.0, 1.8])


def table_verdicts():
    return (
        ["H", "Verdict", "Evidence"],
        [
            ["H1", "Supported", "A1 and A2 reach ρ* = 1.58 percent; A0 is 0 at 10 percent; theoretical gap about 4,100x"],
            ["H2", "Partially supported", "CU moves A1 to 1.75 percent (+11 percent), but blocks A2 completely"],
            ["H3", "Supported", "Keyed FSR is 0 at every budget; memory is unchanged; loud top-k pollution remains"],
            ["H4", "Partially supported", "Verification removes ghost framing and ghost eviction; loud aliases survive"],
            ["H5", "Supported with correction", "CMS and CU recall 1; CountSketch is noisy; HeavyKeeper falls to a fingerprint attack at 0.5 percent"],
            ["H6", "Partially supported", "Ghost eviction exists but costs 5 percent for 10 percent impact"],
            ["H7", "Supported", "All defenses, including exact counting, fail at 0.5 percent"],
        ],
        [1.0, 3.4, 11.8],
    )


TABLE_BUILDERS = {
    "axis": table_axis,
    "params": table_params,
    "hypotheses": table_hypotheses,
    "baseline": table_baseline,
    "attacks": table_attacks,
    "defenses": table_defenses,
    "paired": table_paired,
    "verdicts": table_verdicts,
}

TABLE_NOTES = {
    "baseline": "HeavyKeeper's precision and top-50 recall include fingerprint-collision noise that is present without an attacker.",
    "defenses": "HeavyKeeper's 0.051 eviction is clean-window noise, not an attack effect. Its A1 column refers to random bucket collisions; the targeted fingerprint attack is reported in Section 6.4.",
}


def add_equation(text):
    p = doc.add_paragraph()
    p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(4)
    p.paragraph_format.space_after = Pt(6)
    p.paragraph_format.line_spacing = 1.0
    add_runs(p, text, size=10.5, font="Cambria Math", italic=False)


def add_code(lines):
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Cm(0.5)
    p.paragraph_format.space_before = Pt(5)
    p.paragraph_format.space_after = Pt(8)
    p.paragraph_format.line_spacing = 1.0
    pPr = p._p.get_or_add_pPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), "F5F5F5")
    pPr.append(shd)
    for i, line in enumerate(lines):
        if i:
            p.add_run().add_break()
        run = p.add_run(line.rstrip())
        run.font.name = MONO_FONT
        run._element.rPr.rFonts.set(qn("w:eastAsia"), MONO_FONT)
        run.font.size = Pt(8)


def add_reference(text):
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Cm(0.7)
    p.paragraph_format.first_line_indent = Cm(-0.7)
    p.paragraph_format.space_after = Pt(2)
    p.paragraph_format.line_spacing = 1.0
    p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.LEFT
    add_runs(p, text, size=9)


def add_page_number(paragraph):
    run = paragraph.add_run()
    fld1 = OxmlElement("w:fldChar")
    fld1.set(qn("w:fldCharType"), "begin")
    instr = OxmlElement("w:instrText")
    instr.set(qn("xml:space"), "preserve")
    instr.text = "PAGE"
    fld2 = OxmlElement("w:fldChar")
    fld2.set(qn("w:fldCharType"), "end")
    run._r.append(fld1)
    run._r.append(instr)
    run._r.append(fld2)
    run.font.name = BODY_FONT
    run.font.size = Pt(9)


def add_horizontal_rule(paragraph):
    pPr = paragraph._p.get_or_add_pPr()
    pbdr = OxmlElement("w:pBdr")
    bottom = OxmlElement("w:bottom")
    bottom.set(qn("w:val"), "single")
    bottom.set(qn("w:sz"), "6")
    bottom.set(qn("w:space"), "1")
    bottom.set(qn("w:color"), "000000")
    pbdr.append(bottom)
    pPr.append(pbdr)


doc = Document()
section = doc.sections[0]
section.page_width = Cm(21.0)
section.page_height = Cm(29.7)
section.top_margin = Cm(2.3)
section.bottom_margin = Cm(2.3)
section.left_margin = Cm(2.4)
section.right_margin = Cm(2.4)
section.different_first_page_header_footer = True

normal = doc.styles["Normal"]
normal.font.name = BODY_FONT
normal.font.size = Pt(10.5)
normal.element.rPr.rFonts.set(qn("w:eastAsia"), BODY_FONT)
normal.paragraph_format.space_after = Pt(6)
normal.paragraph_format.line_spacing = 1.15

for name in ("Heading 1", "Heading 2"):
    st = doc.styles[name]
    st.font.name = BODY_FONT
    st.font.color.rgb = RGBColor(0, 0, 0)
    st.font.bold = True
    st.element.rPr.rFonts.set(qn("w:eastAsia"), BODY_FONT)

footer = section.footer
fp = footer.paragraphs[0]
fp.alignment = WD_ALIGN_PARAGRAPH.CENTER
add_page_number(fp)

meta = {}
body_lines = []
for raw in SOURCE.read_text(encoding="utf-8").splitlines():
    if raw.startswith("!"):
        key, _, rest = raw.partition(" ")
        if key in ("!TITLE", "!SUBTITLE", "!KICKER", "!AUTHOR", "!AFFIL", "!EMAIL",
                   "!SUPERVISOR", "!SUPNAME", "!SUPDEG", "!SUPWORK", "!SUPEMAIL", "!DATE"):
            meta[key[1:]] = rest.strip()
    body_lines.append(raw)

p = doc.add_paragraph()
p.paragraph_format.space_before = Pt(54)
p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
run = p.add_run(meta.get("KICKER", "").upper())
run.font.name = BODY_FONT
run.font.size = Pt(10)
run.font.small_caps = True
run.font.color.rgb = RGBColor(0x40, 0x40, 0x40)

p = doc.add_paragraph()
p.paragraph_format.space_before = Pt(18)
p.paragraph_format.space_after = Pt(4)
p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
p.paragraph_format.line_spacing = 1.0
run = p.add_run(meta.get("TITLE", ""))
run.font.name = BODY_FONT
run.font.size = Pt(26)
run.font.bold = True

p = doc.add_paragraph()
p.paragraph_format.space_after = Pt(10)
p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
p.paragraph_format.line_spacing = 1.1
run = p.add_run(meta.get("SUBTITLE", ""))
run.font.name = BODY_FONT
run.font.size = Pt(12.5)
run.font.italic = True

rule = doc.add_paragraph()
rule.paragraph_format.space_before = Pt(6)
rule.paragraph_format.space_after = Pt(28)
add_horizontal_rule(rule)

p = doc.add_paragraph()
p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
p.paragraph_format.space_after = Pt(2)
run = p.add_run(meta.get("AUTHOR", ""))
run.font.name = BODY_FONT
run.font.size = Pt(12.5)
run.font.bold = True

for key, size in (("AFFIL", 10), ("EMAIL", 9.5)):
    p = doc.add_paragraph()
    p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_after = Pt(2)
    run = p.add_run(meta.get(key, ""))
    run.font.name = BODY_FONT
    run.font.size = Pt(size)
    if key == "EMAIL":
        run.font.color.rgb = RGBColor(0x33, 0x33, 0x33)

p = doc.add_paragraph()
p.paragraph_format.space_before = Pt(34)
p.paragraph_format.space_after = Pt(4)
p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
run = p.add_run(meta.get("SUPERVISOR", "").upper())
run.font.name = BODY_FONT
run.font.size = Pt(9.5)
run.font.small_caps = True
run.font.color.rgb = RGBColor(0x40, 0x40, 0x40)

p = doc.add_paragraph()
p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
p.paragraph_format.space_after = Pt(2)
run = p.add_run(meta.get("SUPNAME", ""))
run.font.name = BODY_FONT
run.font.size = Pt(11.5)
run.font.bold = True

for key in ("SUPDEG", "SUPWORK", "SUPEMAIL"):
    p = doc.add_paragraph()
    p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_after = Pt(2)
    run = p.add_run(meta.get(key, ""))
    run.font.name = BODY_FONT
    run.font.size = Pt(9.5)

p = doc.add_paragraph()
p.paragraph_format.space_before = Pt(70)
p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
run = p.add_run(meta.get("DATE", ""))
run.font.name = BODY_FONT
run.font.size = Pt(10.5)

p = doc.add_paragraph()
p.paragraph_format.space_before = Pt(8)
p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
run = p.add_run("Code and data: https://github.com/Abdihamitov/The-Cost-of-a-False-Heavy-Hitter")
run.font.name = BODY_FONT
run.font.size = Pt(9.5)
run.font.color.rgb = RGBColor(0x1a, 0x3d, 0x6d)

in_refs = False
in_code = False
code_lines = []
i = 0
while i < len(body_lines):
    line = body_lines[i].rstrip()
    if in_code:
        if line.strip() == "":
            add_code(code_lines)
            code_lines = []
            in_code = False
        else:
            code_lines.append(line)
        i += 1
        continue
    if line.startswith("!"):
        key, _, rest = line.partition(" ")
        if key == "!PAGEBREAK":
            doc.add_page_break()
        elif key == "!ABSTRACT":
            p = doc.add_paragraph()
            p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
            p.paragraph_format.space_before = Pt(0)
            p.paragraph_format.space_after = Pt(8)
            add_runs(p, "Abstract", size=12, bold=True)
            j = i + 1
            while j < len(body_lines) and body_lines[j].strip() == "":
                j += 1
            if j < len(body_lines):
                p = doc.add_paragraph()
                p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
                p.paragraph_format.left_indent = Cm(0.8)
                p.paragraph_format.right_indent = Cm(0.8)
                p.paragraph_format.space_after = Pt(8)
                p.paragraph_format.line_spacing = 1.12
                add_runs(p, body_lines[j].strip(), size=10.3)
                i = j
        elif key == "!KEYWORDS":
            p = doc.add_paragraph()
            p.paragraph_format.left_indent = Cm(0.8)
            p.paragraph_format.right_indent = Cm(0.8)
            p.paragraph_format.space_after = Pt(6)
            add_runs(p, "Keywords: ", size=9.8, bold=True)
            add_runs(p, rest.strip(), size=9.8, italic=True)
        elif key == "!FIG":
            parts = rest.split("|")
            if len(parts) == 3:
                add_figure(parts[0].strip(), float(parts[1]), parts[2].strip())
        elif key == "!TABLE":
            parts = rest.split("|")
            if len(parts) == 2:
                name = parts[0].strip()
                caption = parts[1].strip()
                headers, rows, widths = TABLE_BUILDERS[name]()
                align = {"axis": "all_left", "params": "mixed2",
                         "hypotheses": "all_left", "verdicts": "all_left"}.get(name, "first")
                add_table(headers, rows, widths, caption, align=align, note=TABLE_NOTES.get(name))
        elif key == "!EQ":
            add_equation(rest.strip())
        elif key == "!CODE":
            in_code = True
        elif key == "!REFERENCES":
            in_refs = True
    elif line.strip() == "":
        pass
    elif in_refs and line.startswith("["):
        add_reference(line.strip())
    elif line.startswith("## "):
        add_heading1(line[3:])
    elif line.startswith("### "):
        add_heading2(line[4:])
    elif line.startswith("- "):
        add_bullet(line[2:])
    else:
        add_body(line.strip())
    i += 1

if code_lines:
    add_code(code_lines)

doc.core_properties.title = meta.get("TITLE", "")
doc.core_properties.author = meta.get("AUTHOR", "")
doc.core_properties.subject = meta.get("SUBTITLE", "")
doc.core_properties.keywords = "DDoS detection; Count-Min Sketch; sketch poisoning; reproducible benchmark"

doc.save(OUT_DOCX)
print(OUT_DOCX)
