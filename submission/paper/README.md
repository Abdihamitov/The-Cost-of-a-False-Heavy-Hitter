# Framing the Innocent

Repository: https://github.com/Abdihamitov/The-Cost-of-a-False-Heavy-Hitter

Clone: `git clone https://github.com/Abdihamitov/The-Cost-of-a-False-Heavy-Hitter.git`

Research work by Abdikhamitov Adel, supervised by Rustamova Dinara Kosheevna.

The final paper is `Framing_the_Innocent.pdf` (20 pages, A4). The editable version is `Framing_the_Innocent.docx`.

## Files

- `paper.md`: source text with a small markup used by `build.py`.
- `build.py`: builds the DOCX from the source, the result CSV, and the figures.
- `figures_framing/`: the five figures used in the paper.
- `Framing_the_Innocent.docx`: editable manuscript.
- `Framing_the_Innocent.pdf`: submission-ready PDF.

## Rebuild

```
python3 build.py
soffice --headless --convert-to pdf --outdir . Framing_the_Innocent.docx
```

The build reads `../sketch-robust-bench/results/runs.csv` and the summary CSV files produced by `python3 ../sketch-robust-bench/python/analyze.py`.

## Note

Other files in this directory, including `paper.html`, `paper.pdf`, and `style.css`, belong to a separate draft and are not used by this build.
