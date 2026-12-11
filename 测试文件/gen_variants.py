# -*- coding: utf-8 -*-
"""生成 2000x1000 的测试 PNG + 各种 <img> 写法片段，供 Word 粘贴宽度实测使用。
纯标准库（zlib 写 PNG），不依赖 Pillow。"""
import base64, os, struct, zlib

OUT = os.path.dirname(os.path.abspath(__file__))
W, H = 2000, 1000

# ---- 造一张彩色渐变 PNG（结构上真实，Word 不关心内容）----
raw = bytearray()
for y in range(H):
    raw.append(0)  # filter type 0
    for x in range(W):
        raw += bytes(((x * 255) // W, (y * 255) // H, 128))

def chunk(tag, data):
    c = struct.pack(">I", len(data)) + tag + data
    return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

png = b"\x89PNG\r\n\x1a\n"
png += chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
png += chunk(b"IDAT", zlib.compress(bytes(raw), 6))
png += chunk(b"IEND", b"")

b64 = base64.b64encode(png).decode("ascii")
src = "data:image/png;base64," + b64

variants = {
    # 现状：明确写像素宽高 → Word 按 96dpi 还原成 1500pt，必然溢出
    "A_px_wh": '<img src="%s" width="%d" height="%d">' % (src, W, H),
    "B_pct_attr": '<img src="%s" width="100%%">' % src,
    "C_pct_style": '<img src="%s" style="width:100%%">' % src,
    "D_maxwidth": '<img src="%s" width="%d" height="%d" style="max-width:100%%;height:auto">' % (src, W, H),
    "E_inch65": '<img src="%s" style="width:6.5in">' % src,
    "F_nosize": '<img src="%s">' % src,
    "G_px_pct": '<img src="%s" width="%d" height="%d" style="width:100%%;height:auto">' % (src, W, H),
    "H_tbl_pct": '<table width="100%%" cellpadding="0" cellspacing="0"><tr><td>'
                 '<img src="%s" style="width:100%%"></td></tr></table>' % src,
}

for name, frag in variants.items():
    with open(os.path.join(OUT, "frag_%s.txt" % name), "w", encoding="utf-8") as f:
        f.write(frag)
print("png bytes =", len(png))
print("variants =", ", ".join(variants))
