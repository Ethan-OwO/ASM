# CROSSGRID

用 32 位元 x86 組合語言（MASM）寫成的 Quoridor 類棋盤遊戲，在 Windows 主控台執行。支援本機雙人、本機四人，以及透過 relay 伺服器的連線對戰。

![主選單](docs/images/menu.png)

![雙人對局](docs/images/gameplay-2p.png)

<details><summary>四人對局</summary>

![四人對局](docs/images/gameplay-4p.png)

</details>

## 特色

- **9 × 9 棋盤、2 或 4 人**：每回合移動一步或放一道牆，先走到對面目標邊的人獲勝。
- **完整規則**：直跳、側跳、多人擁擠時的跳躍限制；放牆時檢查重疊、交叉，並用 BFS 確認每位玩家都還有路可走。
- **鍵盤操作與即時提示**：可走格高亮、放牆預覽（合法綠色、非法紅色）、非法動作的錯誤訊息。
- **連線對戰**：各玩家都主動連到同一個 relay，輸入相同房號即可配對，NAT 後面也能玩。採 lockstep，只傳動作，規則全部由客戶端的組合語言執行。
- **內建自測**：啟動時執行 19 組規則、BFS、編解碼與畫面測試。

## 需求

- Windows（主控台視窗至少 74 × 25，完整版面 110 × 43）
- 建議用 Windows Terminal：棋子畫成圓角方塊（傳統主控台在中文字碼頁下畫不出這些字元，會改用方塊）。遊戲會暫時改調色盤的幾個顏色，離開時還原
- MASM 6.11（`ML`、`LINK`）與 [Irvine32](http://asmirvine.com/) 函式庫，`Irvine32.inc` 與 `irvine32.lib` 需在搜尋路徑上
- 連線對戰另需一台跑 relay 的主機：Python 3.8 以上，只用標準函式庫

## 建置與執行

```bat
git clone https://github.com/Ethan-OwO/CROSSGRID.git
cd CROSSGRID
make.bat
main.exe
```

`make.bat` 要在 repo 根目錄執行，因為 `main.asm` 以根目錄為基準 `INCLUDE src\...`。

啟動後會先印出自測結果，按任意鍵進入主選單：

| 按鍵 | 功能 |
|---|---|
| `1` | 本機雙人 |
| `2` | 本機四人 |
| `3` | 連線對戰 |
| `Q` | 離開 |

## 遊戲規則

| 項目 | 內容 |
|---|---|
| 棋盤 | 9 × 9，座標 (row, col)，左上為 (0,0) |
| 玩家 | P1 紅 (0,4) 往下到 row 8；P2 藍 (8,4) 往上到 row 0 |
| 四人局 | 另加 P3 黃 (4,0) 往右到 col 8；P4 紫 (4,8) 往左到 col 0 |
| 順序 | P2 先手。雙人交替，四人順時針 P2 → P3 → P1 → P4 |
| 牆 | 雙人每人 10 道，四人每人 5 道。每道長 2 格，水平與垂直共用庫存，放下後不能移動 |
| 跳躍 | 相鄰且中間沒有牆時可直跳過對手；對手後方是牆、邊界或另一枚棋子時，改走對手兩側的空格 |
| 放牆限制 | 不可重疊或交叉，也不可讓任何玩家完全無路可走 |

完整規則見 [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) 第 1 節。

## 操作

| 模式 | 按鍵 |
|---|---|
| 移動 | `WASD` / 方向鍵選格、`Enter` 確認、`F` 進入放牆、`Esc` 暫停 |
| 放牆 | `WASD` / 方向鍵移動位置、`R` 旋轉、`Enter` 確認、`Esc` 取消 |
| 暫停 / 結束 | `N` 同模式新局、`M` 回主選單、`Q` 離開；暫停時 `Esc` 繼續 |

## 連線對戰

### 啟動 relay

```bash
python3 server/relay.py              # 預設聽 0.0.0.0:7777
python3 server/relay.py --port 9000  # 改用其他 port
```

本機測試可以直接在自己的電腦跑，伺服器位址填 `127.0.0.1`。要讓不同網路的玩家連線，請放在有公開 IP 的主機上並開放 TCP port。`server/crossgrid-relay.service` 是 systemd 設定範例，部署步驟見 [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) 第 7 節。

### 加入對局

1. 主選單按 `3`，選人數 `2` 或 `4`。
2. 輸入伺服器位址（`IP`、`網域` 或 `IP:port`）。直接按 `Enter` 使用 `src/config.inc` 的 `NET_DEFAULT_HOST`，預設是 GCP 上的公開 relay `34.187.172.23`。
3. 輸入房號（1–8 個英數字）。所有人輸入相同房號，人數到齊後自動開局。
4. 先加入的是 P1，第二位是 P2（先手），依此類推。側欄標 `YOU` 的是自己。
5. 對手回合時可按 `Esc` 開暫停選單（`M` 離開對局、`Q` 結束程式）。任何一人離開或斷線，其他人會看到提示並回到主選單。

連線版不支援斷線重連與「再來一局」，要再玩一次請重新加入房間。

## 畫面更新

遊戲先在記憶體中畫好棋盤、選取提示和訊息，再用一次 `WriteConsoleOutputA` 提交一般畫面。這樣移動游標時就不會先清空主控台。無效按鍵和已到邊界的移動都不重畫，視窗改變時會重新選擇版面。原生文字游標在執行期間隱藏，正常離開時恢復。

完整與精簡版面共用 18,920 bytes 的靜態緩衝區。設計、呼叫次數與縮放處理見[架構的「主控台繪製」一節](docs/ARCHITECTURE.md#主控台繪製)。

## 專案結構

```text
main.asm              程式入口，依相依順序 INCLUDE 所有模組
make.bat              建置腳本
src/config.inc        常數、結構、PROTO
src/core/             棋盤查詢（board.inc）、玩家狀態（player.inc）
src/rules/            BFS 路徑檢查（path.inc）、移動與放牆驗證（rules.inc）
src/game/game.inc     初始化、套用動作、判勝與換手
src/net/net.inc       Winsock 連線與訊息編解碼
src/ui/buffer.inc     主控台設定、字元與顏色緩衝區、矩形輸出
src/ui/               鍵盤輸入（input.inc）、畫面組合（render.inc）、選單（menu.inc）
src/app/              一局的主迴圈（match.inc）、連線大廳（online.inc）
server/               relay 伺服器、單元測試、systemd 設定範例
tests/                啟動自測（含緩衝區與畫面自測 render_tests.inc）
docs/                 架構規格與測試案例
```

模組只能由上往下呼叫，只有 `game.inc` 會修改棋局。資料結構、模組相依與連線協定見 [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)。

## 測試

- **自測**：`src/config.inc` 的 `RUN_BOARD_TESTS EQU 1`（預設）時，`main.exe` 啟動會顯示 19 組 `[PASS]` / `[FAIL]`。設為 `0` 則直接進主選單。全部通過時的預期輸出：

```text
  [PASS] Reset  [PASS] Cells  [PASS] Edges  [PASS] Restart
  [PASS] Codec  [PASS] Goal rows  [PASS] Wall spans  [PASS] Owners
  [PASS] 4P wins  [PASS] Moves  [PASS] Jumps  [PASS] Walls
  [PASS] BFS  [PASS] 4P setup  [PASS] Crowd jumps  [PASS] Actions
  [PASS] 4P walls  [PASS] Buffer  [PASS] Render  Press any key to continue...
```

- **Relay**：`python -m unittest discover server`
- **手動驗收**：規則、介面、畫面與連線的驗收案例見 [docs/TESTING.md](docs/TESTING.md)。

## 參與開發

程式慣例（`PROC` + `INVOKE`、暫存器使用、程序標頭、CRLF 編碼）見 [CLAUDE.md](CLAUDE.md)。改動以 PR 合併到 `main`，開 PR 前請先 rebase 到最新的 `main`。

## 授權

[MIT](LICENSE)
