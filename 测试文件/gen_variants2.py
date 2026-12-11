# -*- coding: utf-8 -*-
"""第二轮：探测 Word 究竟认哪些尺寸写法。图片固定 2000x1000。"""
import base64, os, struct, zlib

OUT = os.path.dirname(os.path.abspath(__file__))
W, H = 2000, 1000

raw = bytearray()
for y in range(H):
    raw.append(0)
    for x in range(W):
        raw += bytes(((x * 255) // W, (y * 255) // H, 128))

def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

png = b"\x89PNG\r\n\x1a\n"
png += chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
png += chunk(b"IDAT", zlib.compress(bytes(raw), 6))
png += chunk(b"IEND", b"")
src = "data:image/png;base64," + base64.b64encode(png).decode("ascii")

# 期望：415.3pt（A4 默认页边距下的正文宽度）；400px→300pt 便于区分
variants = {
    "I_attr_400":   '<img src="%s" width="400" height="200">' % src,
    "J_style_400pt": '<img src="%s" style="width:400pt;height:200pt">' % src,
    "K_style_300pt": '<img src="%s" style="width:300pt">' % src,
    "L_attr400_pct": '<img src="%s" width="400" height="200" style="width:100%%">' % src,
    "M_vml":         '<span style="mso-no-proof:yes"><v:shape style="width:415pt;height:207.5pt">'
                     '<v:imagedata src="%s"/></v:shape></span>' % src,
    "N_vml_img":     '<span style="mso-no-proof:yes"><img src="%s" width="554" height="277" '
                     'style="width:415.3pt;height:207.6pt"></span>' % src,
    "O_pct_only_h":  '<img src="%s" width="100%%" height="30%%">' % src,
    "P_style_in_5_7": '<img src="%s" style="width:5.77in;height:2.88in">' % src,
}

for name, frag in variants.items():
    with open(os.path.join(OUT, "frag2_%s.txt" % name), "w", encoding="utf-8") as f:
        f.write(frag)
print("ok:", ", ".join(variants))
