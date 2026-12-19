"""Regenerate the bundled Chinese fonts from the pinned Google Fonts source."""

import argparse
from hashlib import sha256
from pathlib import Path
from urllib.request import urlopen

from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

REVISION = "1179807583d55291a13604e30b6affd988d08bb4"
BASE = f"https://raw.githubusercontent.com/google/fonts/{REVISION}/ofl/notosanssc/"
ASSETS = Path(__file__).resolve().parents[1] / "NeuralNote" / "Assets"
FONT_HASH = "a3041811a78c361b1de50f953c805e0244951c21c5bd412f7232ef0d899af0da"
LICENSE_HASH = "1c05c68c34f9708415aada51f17e1b0092d2cea709bf4a94cd38114f9e73d7d9"


def checked(path, url_name, digest):
    if not path.is_file():
        with urlopen(BASE + url_name, timeout=60) as response:
            path.write_bytes(response.read())
    data = path.read_bytes()
    if sha256(data).hexdigest() != digest:
        raise ValueError(f"Unexpected SHA-256 for {path}")
    return data


def common_chinese():
    return {
        ord(char)
        for high in range(0xA1, 0xF8)
        for low in range(0xA1, 0xFF)
        for char in bytes((high, low)).decode("gb2312", errors="ignore")
    }


def write_font(source, glyphs, weight, style, destination):
    with TTFont(source, recalcTimestamp=False) as original:
        font = instantiateVariableFont(original, {"wght": weight}, inplace=True)
        family = "NN Chinese"
        names = {
            1: family, 2: style, 3: f"{family} {style} 2.2.1", 4: f"{family} {style}",
            6: f"NNChinese-{style}", 16: family, 17: style,
        }
        for record in font["name"].names[:]:
            if record.nameID in names:
                font["name"].removeNames(record.nameID, record.platformID, record.platEncID, record.langID)
        for name_id, value in names.items():
            font["name"].setName(value, name_id, 3, 1, 0x0409)
        options = subset.Options()
        options.name_IDs = ["*"]
        subsetter = subset.Subsetter(options=options)
        subsetter.populate(unicodes=glyphs)
        subsetter.subset(font)
        font.save(destination)
        print(destination)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cache", type=Path, help="Directory for the source font and OFL text")
    args = parser.parse_args()
    args.cache.mkdir(parents=True, exist_ok=True)
    source = args.cache / "NotoSansSC.ttf"
    checked(source, "NotoSansSC%5Bwght%5D.ttf", FONT_HASH)
    license_text = checked(args.cache / "OFL.txt", "OFL.txt", LICENSE_HASH)
    fonts = ASSETS / "Locales"
    (fonts / "NN-Chinese-OFL.txt").write_bytes(b"\n".join(line.rstrip() for line in license_text.splitlines()) + b"\n")
    catalogue = (fonts / "zh-CN.txt").read_text(encoding="utf-8")
    ui_glyphs = set(range(0x20, 0x100)) | set(map(ord, catalogue)) | {0x2022, 0x2212, 0x266F}
    write_font(source, ui_glyphs | common_chinese(), 400, "Regular", fonts / "NnChineseRegular.ttf")
    write_font(source, ui_glyphs, 600, "Semibold", fonts / "NnChineseSemibold.ttf")


if __name__ == "__main__":
    main()
