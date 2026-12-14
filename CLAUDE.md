# 給 AI 的規則

先讀 `docs/ARCHITECTURE.md`（規格）。這份檔案是硬性規定，衝突時以這裡為準。

## 工具鏈（不可改）

- **32 位元 MASM（ML 6.11）+ Irvine32，Windows Console。** 不要改用 x64、ml64、NASM、UASM/JWasm、C 或其他語言。
- `make.bat` 是課程原版，**不要修改**。它在根目錄執行 `ML /c /coff /Zi main.asm`。
- `main.asm` 的課程範本行不可動：`INCLUDE Irvine32.inc`、`main EQU start@0`、`main PROC`、`exit`、`main ENDP`、`END main`。
- 只能用 Irvine32、Kernel32、User32 已有的函式。不要加新的 .lib。

## 檔案與模組

- 新程序放進 ARCHITECTURE.md 第 3 節對應的檔案。不要新增平行檔案；真的需要時，同時更新 `main.asm` 的 INCLUDE 和 ARCHITECTURE.md。
- **只有 `main.asm` 可以 INCLUDE。** 模組之間不互相 INCLUDE。INCLUDE 順序 = 相依順序，被呼叫者在前。
- 常數一律放 `src/config.inc`，不寫魔術數字（9、8、81、64 都要用 `BOARD_COLS`、`WALL_COLS`、`CELL_COUNT`、`WALL_COUNT`）。
- 模組邊界：
  - 只有 GameManager（`game.inc`）能寫 `gameData`。
  - Rules 試放牆只寫局部副本。
  - 查邊只能用 `GetOpenNeighbor` / `IsWallBetween`，不可自己算牆擋不擋。
  - 規則與 BFS 只讀 `wallAt`，不讀 `wallOwner`。
  - Renderer 唯讀；Input 只改介面狀態。

## 組語寫法

- 一般程序用 `PROC` + 具名參數 + `INVOKE`（stdcall）。需要時用 `LOCAL`。
- 回傳值放 EAX：`Is…/Has…` 回傳 1/0；`Validate…/Try…` 回傳 `RESULT_OK = 0` 或具名錯誤碼。
- EAX、ECX、EDX 可被破壞。動到 EBX、ESI、EDI 要寫在 `USES`。回傳 EAX 的程序不能 `USES eax`。
- **`INVOKE` 傳 `ADDR 區域變數` 時會用 `lea eax` 暗中改掉 EAX**。不要同時把 EAX 當參數傳。
- 範圍檢查用無號比較 `cmp … / jae`，負數自然會被擋。用格號定址前先排除 `NO_CELL` / `NO_ANCHOR`。
- 讀 BYTE 用 `movzx`。`div` 前先 `xor edx, edx`。
- 每個程序上方用固定格式的註解標頭：Procedure、功能、輸入、輸出、修改、副作用、演算法。

## 編碼

- `.asm` / `.inc`：UTF-8 無 BOM、**CRLF**。`.gitattributes` 設了 `-text`，Git 不會幫你轉，請用正確換行存檔。
- 中文只能出現在 `;` 註解裡。字串、識別字一律 ASCII。

## 測試與誠實回報

- 只有在 Windows 實機跑 `make.bat` + `main.exe` 才算驗證過。沒有跑過就寫「未驗證」，**不要宣稱通過**。
- 不要把模擬器、暫存腳本、只能在某一台電腦跑的工具的結果寫進文件。
- 改規則時，同時在 `tests/board_tests.inc` 或 `docs/TESTING.md` 補對應的案例。

## Repo 規則

- 不要 commit：`.exe/.obj/.pdb/.lst`、PDF、影片、圖片、產生的資料檔。
- 一律開 PR 到 `main`，一個 PR 只做一件事。
- 文件保持精簡：只寫規格和規則，不寫過程紀錄、報告或長篇說明。介面改了才更新 ARCHITECTURE.md。
