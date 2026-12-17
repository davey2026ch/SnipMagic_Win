# -*- coding: utf-8 -*-
"""v4.2.7 双平台发版：Gitee + GitHub 建 release、传 exe 附件、匿名复核。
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

TAG = "v4.2.7"
TITLE = "v4.2.7 修复网页粘贴保存丢图 + 复制后可正常粘贴到 Foxmail 正文"
BODY = """## 修复：网页编辑器粘贴截图，保存后图片丢失

- 浏览器里往网页富文本编辑器（如禅道、在线文档）粘贴截图，以前点保存后图片会消失：
  剪贴板里除了图片，还附了一份网页格式的内嵌图片（base64），编辑器优先用了它，
  后台保存时这类内嵌图片会被过滤掉
- 现在浏览器等网页程序来粘贴时只提供纯图片，网页编辑器自动走自己的图片上传流程，
  保存后图片正常保留

## 修复：复制后无法粘贴到 Foxmail 正文

- 上一版只在截图那一刻前台是办公/邮件软件时才附带网页格式，如果是先截图、
  再切到 Foxmail 粘贴，剪贴板里只有位图，Foxmail 不认，因此粘不进去
- 现在复制后程序会自动跟随当前前台窗口：
  - 切到 Foxmail / Word / WPS / Outlook 等办公、邮件软件时，自动补上它需要的网页格式，
    粘贴正文正常出图；
  - 切回浏览器或其他窗口时自动撤掉，网页端仍只看到纯图片，不会重新出现“保存丢图”
- 保留 Word/WPS 自动适配正文宽度：超过 550 像素的图等比缩小，不再溢出页面

## 顺带

- 截图内容默认仍只在内存与剪贴板中流转、不落盘；只有手动打开“邮件客户端兼容”开关
  才会写一张临时 PNG，退出即删
- ini 新增 `ClipboardHtmlMode`（0=智能默认，1=总是带网页格式，2=从不带），一般无需改动

## 说明

- 只上传 exe 一个附件，免安装、解压即用、不写注册表
- 配置文件 `SnipMagic.ini` 与 exe 同目录，升级时保留（快捷键和你填过的接口令牌都在里面）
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
                            for v in ("4.2.6", "4.2.5", "4.2.4", "4.2.3", "4.2.2", "4.2.1", "4.2.0")))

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
