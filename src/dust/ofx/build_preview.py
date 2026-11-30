from pathlib import Path


here = Path(__file__).resolve().parent
output = here.parents[2] / "outputs" / "LightBlack Dust Shuffle Preview.html"
template = (here / "preview.html.in").read_text(encoding="utf-8")
for token, name in (
    ("DATA", "preview_data.json"),
    ("SCHEDULE", "preview_schedule.js"),
    ("APP", "preview_app.js"),
):
    placeholder = f"/*LIGHTBLACK_{token}*/"
    assert template.count(placeholder) == 1
    template = template.replace(placeholder, (here / name).read_text(encoding="utf-8"))
output.write_text(template, encoding="utf-8")
print(f"{output.name} ({output.stat().st_size / 1e6:.1f} MB)")
