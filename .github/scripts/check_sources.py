#!/usr/bin/env python3
"""CI 的原始碼格式檢查。

雲端 runner 沒有課程用的 ML 6.11 與 Irvine32，無法真的組譯，
所以這裡只抓「合併後才發現」最常見的低級錯誤：
  1. .asm / .inc 必須是 UTF-8、無 BOM、全部 CRLF 換行
  2. 每個檔案的 PROC / ENDP 名稱必須一一配對（不能漏寫或拼錯）
  3. 不能把組譯、連結產物（.obj、.exe、.pdb ...）commit 進 repo
"""
import re
import subprocess
import sys

ARTIFACT_EXT = {".obj", ".exe", ".pdb", ".ilk", ".lst", ".map", ".err", ".dmp"}
PROC_RE = re.compile(r"^\s*([A-Za-z_@$?][\w@$?]*)\s+PROC\b", re.IGNORECASE)
ENDP_RE = re.compile(r"^\s*([A-Za-z_@$?][\w@$?]*)\s+ENDP\b", re.IGNORECASE)


def tracked_files():
    out = subprocess.run(["git", "ls-files", "-z"], capture_output=True, check=True).stdout
    return [p for p in out.decode("utf-8").split("\0") if p]


def strip_comment(line):
    # 只去掉引號外的 ; 註解
    quote = None
    for i, ch in enumerate(line):
        if quote:
            if ch == quote:
                quote = None
        elif ch in "'\"":
            quote = ch
        elif ch == ";":
            return line[:i]
    return line


def check_source(path, errors):
    data = open(path, "rb").read()
    if data.startswith(b"\xef\xbb\xbf"):
        errors.append(f"{path}: 含 UTF-8 BOM，ML 6.11 會讀錯，請存成「UTF-8（無 BOM）」")
    try:
        text = data.decode("utf-8")
    except UnicodeDecodeError as e:
        errors.append(f"{path}: 不是合法 UTF-8（位元組 {e.start}），請確認編輯器編碼")
        return
    lf_only = data.count(b"\n") - data.count(b"\r\n")
    if lf_only:
        errors.append(f"{path}: 有 {lf_only} 行只用 LF 換行，請改成 CRLF（VS Code 右下角切換）")

    stack = []
    for no, raw in enumerate(text.splitlines(), 1):
        line = strip_comment(raw)
        m = PROC_RE.match(line)
        if m:
            stack.append((m.group(1), no))
            continue
        m = ENDP_RE.match(line)
        if m:
            name = m.group(1)
            if not stack:
                errors.append(f"{path}:{no}: `{name} ENDP` 沒有對應的 PROC")
            elif stack[-1][0].lower() != name.lower():
                errors.append(f"{path}:{no}: `{name} ENDP` 與第 {stack[-1][1]} 行的 `{stack[-1][0]} PROC` 不符")
                stack.pop()
            else:
                stack.pop()
    for name, no in stack:
        errors.append(f"{path}:{no}: `{name} PROC` 缺少 ENDP")


def main():
    errors = []
    files = tracked_files()
    for path in files:
        lower = path.lower()
        if any(lower.endswith(ext) for ext in ARTIFACT_EXT):
            errors.append(f"{path}: 這是建置產物，不應 commit（請 git rm --cached）")
        elif lower.endswith((".asm", ".inc")):
            check_source(path, errors)
    for e in errors:
        print(f"::error::{e}")
    checked = sum(1 for p in files if p.lower().endswith((".asm", ".inc")))
    print(f"檢查 {checked} 個 .asm/.inc 檔，{len(errors)} 個問題")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
