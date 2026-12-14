# CROSSGRID｜雙人策略迷宮

組合語言課程期末專案。Windows Console 上的本機雙人走迷宮對戰：輪流移動棋子或放牆，先抵達對面整排的人獲勝。以 MASM x86 32 位元與 Irvine32 撰寫。

- 完整規格、記憶體配置與模組設計：[ARCHITECTURE.md](ARCHITECTURE.md)
- 建置步驟、驗收案例與目前測試結果：[TESTING.md](TESTING.md)

## 建置與執行

需要課程提供的 Windows 環境（ML 6.11、32 位元 LINK、`Irvine32.inc` / `irvine32.lib` 已在搜尋路徑內）。

```bat
make.bat
main.exe
```

`config.inc` 的 `RUN_BOARD_TESTS EQU 1` 會在棋盤下方印出自我測試結果，全部顯示 `[PASS]` 才算通過。詳細步驟見 [TESTING.md 第 1 節](TESTING.md)。

## 檔案結構

| 檔案 | 內容 |
|---|---|
| `main.asm` | 入口，依序 `INCLUDE` 其他檔案（唯一的組譯來源） |
| `config.inc` | 常數、結構、PROTO 宣告 |
| `model.inc` | 棋盤、牆表與相鄰查詢 |
| `game.inc` | 初始化、回合、判勝 |
| `console.inc` | 畫面繪製與鍵盤輸入 |
| `rules.inc`、`path.inc` | 移動 / 放牆驗證、BFS（Phase 3、4 新增） |
| `board_tests.inc` | 自我測試 |
| `tests/`、`output/pdf/` | 參考對局紀錄與影片分析 |

## 分工

| 成員 | GitHub | 負責範圍 |
|---|---|---|
| A | @Ethan-OwO | 待填 |
| B | 待填 | 待填 |
| C | 待填 | 待填 |

## 協作流程

`main` 受保護，不能直接 push，所有修改都要走 PR。

1. 開工前先開 issue（用「開發任務」模板），或認領現有的 issue。
2. 從最新的 `main` 開分支：
   ```bash
   git switch main && git pull
   git switch -c phase3/try-move      # 命名：phaseN/簡短描述，或 fix/簡短描述
   ```
3. 小步 commit，訊息寫「做了什麼」，例如 `Add TryMove straight jump check`。
4. push 後開 PR，照模板填寫測試方式。CI 通過且至少 1 位組員 approve 後才能合併。
5. 合併使用 **Squash and merge**，合併後刪除分支。
6. 別人的 PR 合進 `main` 後，自己的分支用 `git pull origin main` 跟上，衝突在自己的分支解決。

### 撰寫規則

- `.asm`、`.inc` 一律存成 **UTF-8（無 BOM）+ CRLF**。`.gitattributes` 設定 Git 不轉換換行，所以編輯器存成什麼就會 commit 什麼。CI 會擋下 BOM、LF 換行和 PROC / ENDP 不成對。
- 新檔案只由 `main.asm` `INCLUDE` 一次，其他檔案之間不互相引入。
- 每個 Procedure 寫標頭註解（功能、輸入、輸出、修改的暫存器、副作用），格式參考 `main.asm`。
- 不要 commit `.obj`、`.exe`、`.pdb` 等產物，`.gitignore` 已排除。

### CI 檢查什麼

GitHub 的雲端機器沒有課程版 ML 與 Irvine32，所以 CI **不會真的組譯**，只做格式檢查（[check_sources.py](.github/scripts/check_sources.py)）。能不能編譯過仍要在本機跑 `make.bat` 確認，並在 PR 勾選。
