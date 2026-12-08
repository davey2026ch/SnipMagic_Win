# -*- coding: utf-8 -*-
"""v4.2.4 双平台发版：Gitee + GitHub 建 release、传 exe 附件、匿名复核。
令牌从环境变量读取（GITEE_TOKEN / GH_TOKEN），绝不写进文件。"""
import hashlib
import json
import os
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

REPO_GITEE = "mrpu2020/SnipMagic_Win"
REPO_GH = "davey2026ch/SnipMagic_Win"
API_GITEE = "https://gitee.com/api/v5/repos/" + REPO_GITEE
API_GH = "https://api.github.com/repos/" + REPO_GH
UP_GH = "https://uploads.github.com/repos/" + REPO_GH

DIST = r"F:\Projects\截图工具\dist"
EXE_LOCAL = os.path.join(DIST, "截图大师SnipMagic.exe")

TAG = "v4.2.4"
TITLE = "v4.2.4 程序内复制粘贴不再多出浅色边框 + 框选区域可拖手柄调大小/拖动复制剪切"
BODY = """## 修复：程序内复制粘贴会多出一圈浅色边框

- 以前在自己程序里「复制 → 粘贴」一块画面（同页签或跨页签），贴进来的那块图四周会多出
  一圈更亮的细线，图里的字也轻微发虚
- 原因是图片被贴在了非整数像素的位置上，又被重新计算了一遍像素
- **现在贴着的位置对齐像素，粘贴进来的内容和原来逐像素一致**，没有边框、不发虚
- 「复制到外部软件时加边框」这个设置项保持原样：只有复制到外部（微信、Word 等）时才按
  设置决定是否加那 1 像素内边框，程序内部粘贴永远不加

## 新增：「选择」框选区域可以当对象来调

- 框选完之后**只是选区**，不会变成浮动图层
- 选区上出现黑色小方块手柄（四角 + 四边中点）：鼠标压上去光标会变成对应的拉伸箭头，
  拖动即可精确调整选区大小，**拖动时鼠标旁实时显示「宽 × 高」**（尺寸按整像素走）
- 鼠标进到选区内部变成四向箭头：按住拖动把这块画面**抠起来变成浮动图层**（原位置填白）；
  **按住 Ctrl 拖动 = 复制一份**，原位置保持原样
- 新增 **Ctrl+X 剪切**（复制 + 原位置填白）；剪切/复制后 Ctrl+V 即可粘贴成新的浮动图层
- 浮动图层（抠出来的、粘贴出来的）同样带这八个手柄，拖动可自由改大小（不锁比例）
- 状态栏与提示文案同步更新，缩小查看时手柄的点击范围也按屏幕像素补足

## 说明

- 只上传 exe 一个附件，解压即用、不写注册表
- 配置文件 `SnipMagic.ini` 与 exe 同目录，升级时请保留（快捷键和你填过的接口令牌都在里面）
"""

GITEE_TOKEN = os.environ.get("GITEE_TOKEN", "")
GH_TOKEN = os.environ.get("GH_TOKEN", "")
if not GITEE_TOKEN or not GH_TOKEN:
    print("NO TOKEN (GITEE_TOKEN / GH_TOKEN)")
    sys.exit(1)


def sha256b(data):
    return hashlib.sha256(data).hexdigest()


def http(url, data=None, headers=None, method="GET", retries=2):
    last = None
    for attempt in range(retries + 1):
        try:
            req = urllib.request.Request(url, data=data,
                                         headers=headers or {}, method=method)
            with urllib.request.urlopen(req, timeout=180) as r:
                return r.status, r.read()
        except urllib.error.HTTPError as e:
            return e.code, e.read()
        except Exception as e:
            last = e
            time.sleep(2)
    raise last


def multipart(filepath, field="file"):
    content = open(filepath, "rb").read()
    boundary = "----snipmagic" + os.urandom(8).hex()
    fn = os.path.basename(filepath)
    part = (("--%s\r\nContent-Disposition: form-data; name=\"%s\"; filename=\"%s\"\r\n"
             "Content-Type: application/octet-stream\r\n\r\n" % (boundary, field, fn))
            ).encode("utf-8") + content + ("\r\n--%s--\r\n" % boundary).encode("utf-8")
    return part, "multipart/form-data; boundary=" + boundary


results = []


def log(msg, ok=True):
    results.append((msg, ok))
    print(("OK   " if ok else "FAIL ") + msg, flush=True)


# ============ 本地检查 ============
raw = open(EXE_LOCAL, "rb").read()
exe_sha = sha256b(raw)
print("本地 exe: %s  %d 字节  sha256=%s" % (EXE_LOCAL, len(raw), exe_sha), flush=True)
ver = TAG.lstrip("v")
log("exe 内嵌版本串 == %s" % ver, ver.encode("utf-16-le") in raw)
log("exe 无旧版本残留", all(v.encode("utf-16-le") not in raw
                            for v in ("4.2.3", "4.2.2", "4.2.1", "4.2.0", "4.1.1")))

# ============ Gitee ============
st, body = http(API_GITEE + "/releases?access_token=" + GITEE_TOKEN + "&per_page=20")
deleted = False
try:
    for rel in json.loads(body.decode("utf-8")):
        if rel.get("tag_name") == TAG:
            http(API_GITEE + "/releases/%d?access_token=" % rel["id"] + GITEE_TOKEN,
                 method="DELETE")
            deleted = True
except Exception as e:
    print("枚举 Gitee releases 失败:", e)
log("Gitee 清理同名旧 release: %s" % ("已删" if deleted else "无"))

payload = json.dumps({
    "access_token": GITEE_TOKEN,
    "tag_name": TAG,
    "target_commitish": "master",
    "name": TITLE,
    "body": BODY,
    "prerelease": False,
}, ensure_ascii=False).encode("utf-8")
st, body = http(API_GITEE + "/releases", data=payload,
                headers={"Content-Type": "application/json; charset=utf-8"}, method="POST")
log("Gitee 建 release: HTTP %d" % st, st in (200, 201))
if st not in (200, 201):
    print(body.decode("utf-8", "replace")[:600])
    sys.exit(1)
gitee_rid = json.loads(body.decode("utf-8"))["id"]
print("  Gitee release id:", gitee_rid, flush=True)

part, ctype = multipart(EXE_LOCAL)
st, body = http(API_GITEE + "/releases/%d/attach_files" % gitee_rid,
                data=part, method="POST",
                headers={"Content-Type": ctype,
                         "Authorization": "token " + GITEE_TOKEN})
log("Gitee 上传附件 截图大师SnipMagic.exe: HTTP %d" % st, st in (200, 201))
if st not in (200, 201):
    print(body.decode("utf-8", "replace")[:400])

# ============ GitHub ============
st, body = http(API_GH + "/releases/tags/" + TAG,
                headers={"Authorization": "Bearer " + GH_TOKEN})
if st == 200:
    old = json.loads(body.decode("utf-8"))
    st2, _ = http(API_GH + "/releases/%d" % old["id"],
                  headers={"Authorization": "Bearer " + GH_TOKEN}, method="DELETE")
    log("GitHub 清理同名旧 release: HTTP %d" % st2, st2 in (204, 404))
    time.sleep(1)
else:
    log("GitHub 无同名 release (HTTP %d)" % st, st == 404)

payload = json.dumps({
    "tag_name": TAG,
    "target_commitish": "master",
    "name": TITLE,
    "body": BODY,
    "prerelease": False,
}, ensure_ascii=False).encode("utf-8")
st, body = http(API_GH + "/releases", data=payload,
                headers={"Content-Type": "application/json; charset=utf-8",
                         "Authorization": "Bearer " + GH_TOKEN}, method="POST")
log("GitHub 建 release: HTTP %d" % st, st in (200, 201))
if st not in (200, 201):
    print(body.decode("utf-8", "replace")[:600])
    sys.exit(1)
gh_rid = json.loads(body.decode("utf-8"))["id"]
print("  GitHub release id:", gh_rid, flush=True)

url = "%s/releases/%d/assets?name=%s" % (UP_GH, gh_rid, urllib.parse.quote("SnipMagic.exe"))
st, body = http(url, data=raw, method="POST",
                headers={"Authorization": "Bearer " + GH_TOKEN,
                         "Content-Type": "application/octet-stream"})
log("GitHub 上传 SnipMagic.exe: HTTP %d" % st, st in (200, 201))
if st in (200, 201):
    aid = json.loads(body.decode("utf-8"))["id"]
    st, body = http("%s/releases/assets/%d" % (API_GH, aid),
                    data=json.dumps({"name": "SnipMagic.exe",
                                     "label": "截图大师SnipMagic.exe"}).encode("utf-8"),
                    method="PATCH",
                    headers={"Content-Type": "application/json",
                             "Authorization": "Bearer " + GH_TOKEN})
    log("GitHub 补中文 label: HTTP %d" % st, st == 200)
else:
    print(body.decode("utf-8", "replace")[:400])

# ============ 匿名复核 ============
# Gitee 匿名 API 经常 403 Rate Limit，拿不到 JSON 时退回「直接下载附件比哈希」
st, body = http("https://gitee.com/api/v5/repos/" + REPO_GITEE + "/releases/latest")
gitee_api_ok = False
try:
    latest = json.loads(body.decode("utf-8"))
    gitee_api_ok = True
except Exception:
    latest = {}
if gitee_api_ok:
    log("Gitee latest tag = %s" % latest.get("tag_name"), latest.get("tag_name") == TAG)
    seen = 0
    for a in (latest.get("assets") or []):
        n = a.get("name", "")
        if re.match(r"^v?\d+\.\d+\.\d+(\.\d+)?\.(zip|tar\.gz)$", n):
            continue
        if not n.endswith(".exe"):
            continue
        seen += 1
        st, data = http(a["browser_download_url"])
        match = (n == "截图大师SnipMagic.exe") and sha256b(data) == exe_sha
        log("Gitee 附件 %s 下载 %d 字节 哈希一致=%s" % (n, len(data), match), match)
    log("Gitee 附件只有 exe 一个", seen == 1)
else:
    print("Gitee 匿名 API 被限流（HTTP %d），改用直连下载复核" % st, flush=True)
    url = ("https://gitee.com/" + REPO_GITEE + "/releases/download/" + TAG + "/"
           + urllib.parse.quote("截图大师SnipMagic.exe"))
    st2, data = http(url)
    match = st2 == 200 and sha256b(data) == exe_sha
    log("Gitee 直连下载 截图大师SnipMagic.exe %d 字节 哈希一致=%s" % (len(data), match), match)

st, body = http(API_GH + "/releases/latest",
                headers={"Accept": "application/vnd.github+json"})
latest = json.loads(body.decode("utf-8"))
log("GitHub latest tag = %s" % latest.get("tag_name"), latest.get("tag_name") == TAG)
assets = latest.get("assets") or []
log("GitHub 附件只有 exe 一个", len(assets) == 1)
for a in assets:
    n, label, digest = a.get("name", ""), a.get("label", ""), a.get("digest", "")
    ok = (n == "SnipMagic.exe" and label == "截图大师SnipMagic.exe"
          and digest == "sha256:" + exe_sha)
    log("GitHub 附件 %s (label=%s) %d 字节 digest 一致=%s"
        % (n, label, a.get("size", 0), ok), ok)

print("\n本地 exe sha256 = %s" % exe_sha)
print("RESULT=" + ("PASS" if all(ok for _, ok in results) else "FAIL"))
