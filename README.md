# E組 T12 社區獨居與偽獨居活動感測及訪視系統

Capstone E 組（115 智慧雨林人才培育計畫）針對痛點 16「社區獨居與偽獨居訪視」的非影像感測方案：以 ESP32 搭配人體感測器偵測長輩在家中的活動狀態，長時間無活動時發出警示，提醒關懷志工電話確認或到宅訪視；同時將志工訪視簡記整理為標準化訪視紀錄草稿並標示轉介風險，須由社區據點社工確認後才生效。全程不使用鏡頭與錄音，僅以去識別化代號（`home01`、`Case_C01`）記錄個案。

## PIR 轉換說明（重要）

> **原本的 LD2420 雷達版韌體已被取代，請改用 PIR 版：`firmware/T12_PIR.ino`。**

### 為什麼轉換

PIR 版沿用已驗證可用的 PIR 參考韌體架構（HC-SR501 on GPIO 27、蜂鳴器 on GPIO 26、每 2 秒上傳、30 秒暖機、30 秒無移動警示），該架構已在另一組 T12 獨居感測專案中完成端到端驗證（儀表板可即時顯示狀態、電量與警示）。雷達版（`firmware/T12_LD2420_雷達版.ino`）未經同等驗證，且 LD2420 需額外調校距離與靈敏度參數、成本較高；為求穩定可重現，E 組整合版統一改用 PIR。

### 改了什麼

| 項目 | 雷達版（舊，僅保留對照） | PIR 版（現行，`firmware/T12_PIR.ino`） |
|---|---|---|
| 感測器 | LD2420 24GHz 毫米波雷達（可偵測呼吸微動） | HC-SR501 PIR 人體紅外線（偵測移動；靜坐不動可能誤判為無人，需留意） |
| 感測腳位 | 雷達 OT2 → GPIO 27 | PIR OUT → GPIO 27（同一支腳位改接 PIR） |
| 警示輸出 | 警示 LED → GPIO 25 | 有源蜂鳴器 → GPIO 26 |
| 門磁 | GPIO 32（開門視為活動） | 移除（PIR 單一感測；如需門磁可再加回） |
| 電池檢測 | 無 | 新增 GPIO 34（100k:100k 分壓，18650 電壓→電量 %，沿用已驗證參考韌體） |
| 暖機 | 無 | 30 秒暖機，期間只回報 `WARMUP`、不上報警示 |
| 上傳頻率 | 無定期上傳，僅警報時發佈一次 | 每 2 秒定期上傳狀態至 `t12/status/home01` |
| 警示門檻 | 4 小時無活動 | 30 秒無移動即警示（**測試用門檻**；正式部署請把 `NO_MOTION_LIMIT` 改回 4 小時，與 `handleSensorAlarm()` 的 4 小時「高」警示門檻一致） |
| MQTT 主題 | `t12/alarm/home01` | 保留 `t12/alarm/home01`（警示）；新增 `t12/status/home01`（定期狀態） |
| 警示 payload | `{"sensor":"LD2420","idle_h":<小時>}` | `{"sensor":"HC-SR501","idle_h":<小時>}`（格式相同，`handleSensorAlarm()` 可直接取用 `idle_h` 為 `idleHours`） |
| 狀態 payload | 無 | `{"sensor":"HC-SR501","status":"NORMAL\|ALERT\|WARMUP","idle":<秒>,"idle_h":<小時>,"battery":<電量%>,"voltage":<電壓V>}` |
| MQTT broker | 區網 `192.168.0.100` | 預設公開測試 broker `broker.emqx.io`（已驗證可用）；若改回區網部署，把 `MQTT_SERVER` 改回 `192.168.0.100` 並確保 ESP32 與接收端在同一區網 |

### 注意事項

- PIR 無法偵測靜止不動的人（例如久坐、睡著、跌倒昏迷），這是與雷達版最大的能力差異；若個案常長時間靜坐，建議縮短警示門檻或加裝門磁／多點 PIR。
- 正式部署前，請把 `NO_MOTION_LIMIT` 由 30 秒改為 4 小時（`4UL * 3600 * 1000`），否則會頻繁誤報。
- 原雷達版韌體 `firmware/T12_LD2420_雷達版.ino` 保留在 repo 內，僅供對照與未來需要呼吸微動偵測時參考，**請勿同時燒錄兩個版本**。

## 檔案說明

| 檔案 | 說明 |
|---|---|
| `index.html` | 瀏覽器版儀表板（repo 根目錄，直接用瀏覽器開啟即可）。由 `data/exports/e_group_community_dashboard.html` 改寫而來：保留 2026-12-09 匯出紀錄的呈現，另內嵌資料 JSON 並移植 `src/t12CommunityMonitor.js` 的邏輯，可即時試算感測警示與訪視草稿 |
| `README.md` | 本說明文件 |
| `firmware/T12_PIR.ino` | **現行韌體**：HC-SR501 PIR 版（ESP32 + Arduino IDE） |
| `firmware/T12_LD2420_雷達版.ino` | 舊版韌體：LD2420 雷達版，僅保留對照 |
| `src/t12CommunityMonitor.js` | 核心邏輯（Node/ESM）：`handleSensorAlarm()` 感測警示分級、`draftVolunteerVisitReport()` 訪視草稿與風險標示、`buildEGroupHtml()` 儀表板產生 |
| `scripts/runDemo.js` | Node 示範程式：產生兩筆警示與兩筆訪視紀錄，匯出 JSON 與 HTML 至 `data/exports/` |
| `package.json` | Node 專案設定（`"type": "module"`，`npm run demo`） |
| `data/exports/2026-12-09_E組T12感測與訪視報告.json` | 2026-12-09 示範匯出的警示與訪視紀錄 JSON |
| `data/exports/e_group_community_dashboard.html` | 2026-12-09 示範匯出的靜態儀表板（`index.html` 的改寫來源） |
| `docs/程式及步驟.md` | 原始程式及步驟說明文件 |

## 使用方式 / 安裝步驟

### A. 瀏覽器版儀表板（不需安裝）

直接用瀏覽器開啟 repo 根目錄的 `index.html` 即可（可離線使用，資料已內嵌）。頁面包含：

1. 2026-12-09 警示清單與訪視紀錄（匯出紀錄，原樣呈現）；
2. 「模擬感測警示」表單：輸入設備代號、個案代號、無活動時數，即時試算警示等級與建議處置；
3. 「新增志工訪視紀錄」表單：輸入志工簡記，即時產生標準化訪視草稿與轉介風險標示。

> 韌體（ESP32）無法在瀏覽器中執行，瀏覽器版僅涵蓋 JS 監測與訪視邏輯；韌體請依下列步驟燒錄。

### B. Node 版示範（產生匯出檔）

```bash
node scripts/runDemo.js
# 或
npm run demo
```

- 需求：Node.js 18 以上（本 repo 以 Node v24 驗證語法）；無任何第三方依賴，不需 `npm install`。
- 執行後會在 `data/exports/` 重新產生 `2026-12-09_E組T12感測與訪視報告.json` 與 `e_group_community_dashboard.html`，並在終端機印出警示與風險摘要。

### C. ESP32 韌體燒錄（PIR 版）

1. 以 Arduino IDE 開啟 `firmware/T12_PIR.ino`。
2. 安裝所需函式庫：`PubSubClient` 與 `WiFiManager`（作者 tzapu，三層配網用）（Arduino Library Manager 搜尋安裝）；`WiFi.h`／`Preferences.h` 為 ESP32 核心內建，不需另裝。開發板請選 ESP32 Dev Module，並安裝 ESP32 board package。
3. Wi-Fi 不用改程式：燒錄後裝置走三層配網（記憶上次網路 → `DEFAULT_WIFI_LIST` 預設清單 → 熱點 `GroupE-Setup` 繁中配網頁，見下節；**ESP32 僅支援 2.4 GHz**）。只需確認 `DEVICE_ID`（預設 `home01`）與 `MQTT_SERVER`（預設 `broker.emqx.io`；區網部署請改回 `192.168.0.100`）。預設清單僅為佔位符（`YOUR_WIFI_SSID`／`YOUR_WIFI_PASSWORD`，會自動跳過），請勿把真實密碼 commit 進 repo。
4. 接線：HC-SR501 OUT → GPIO 27、VCC → 5V、GND → GND；有源蜂鳴器 + → GPIO 26、− → GND；電池檢測（選配）100k:100k 分壓 → GPIO 34。
5. 燒錄後開啟序列監控（115200 baud）：暖機 30 秒後，每 2 秒會印出上傳的 payload；30 秒無移動會觸發蜂鳴器並發佈警示至 `t12/alarm/home01`。
6. 正式部署前，把 `NO_MOTION_LIMIT` 改為 4 小時（見上方「PIR 轉換說明」）。

## Wi-Fi 三層配網（免改程式換 Wi-Fi）

韌體（`firmware/T12_PIR.ino` 與 `firmware/T12_LD2420_雷達版.ino` 兩支皆已套）已套三層配網，換 Wi-Fi 不用改程式重燒：

1. **記憶上次網路**：Preferences 記住上次成功連上的 Wi-Fi，開機先試連 10 秒。
2. **預設清單**：`DEFAULT_WIFI_LIST` 逐組試連（公開版只有 placeholder `YOUR_WIFI_SSID`／`YOUR_WIFI_PASSWORD`，會自動跳過；自己燒錄版可填常用熱點，但真密碼切勿推上公開 repo）。
3. **配網熱點**：都連不上時裝置開熱點 `GroupE-Setup`（密碼 `12345678`），手機連上後開 `192.168.4.1` 選網路輸密碼，成功後存入 Preferences。配網頁為繁體中文介面（WiFiManager 內建語言無中文，故以 `setTitle`＋`setCustomHeadElement` 注入 JS 翻譯按鈕／標籤／placeholder，只注入 script 不注入 style 以免覆蓋原 CSS；裝置資訊頁少數技術名詞保留英文）。

- **遠端切換**：裝置已連網時，儀表板「Wi-Fi 設定」區塊經 MQTT 指令 topic `t12/cmd/home01` 送 `CMD_SCAN_WIFI`（裝置以 `WIFI_LIST:` 清單回狀態 topic `t12/status/home01`）與 `CMD_SET_WIFI:<ssid>|<password>`（試連 15 秒，成功寫入 Preferences 並回 `WIFI_SWITCH_OK:<ssid>`，失敗自動退回原 Wi-Fi 並回 `WIFI_SWITCH_FAIL`）。既有狀態 topic 與 payload 格式不變。
- **重置配網**：長按 BOOT 鍵（GPIO0）3 秒清除配網紀錄並重啟，重新進入配網。
- **需安裝函式庫**：Arduino Library Manager 安裝 **WiFiManager**（作者 tzapu）與 **PubSubClient**；`WiFi.h`、`Preferences.h` 為 ESP32 核心內建。
- **注意**：配網熱點開啟期間（最長 180 秒）主迴圈暫停；遠端切換的密碼經公開 MQTT broker 傳輸，展示／家用可接受，客戶正式部署建議改私有 broker。儀表板 `index.html` 第 5 節含「Wi-Fi 設定」區塊。注意雷達版 broker 為區網 `192.168.0.100`，其遠端切換需儀表板與裝置連同一 broker；PIR 版（公開 broker）可直接用儀表板切換，配網熱點兩版皆可用。

## 技術棧

- **韌體**：ESP32（Arduino 框架）＋ HC-SR501 PIR ＋ 有源蜂鳴器 ＋ PubSubClient（MQTT）
- **通訊**：MQTT（`t12/status/<deviceId>` 定期狀態、`t12/alarm/<deviceId>` 警示；預設 broker `broker.emqx.io:1883`）
- **監測與訪視邏輯**：Node.js（ESM，無第三方依賴）／瀏覽器原生 JavaScript（`index.html` 內嵌移植版）
- **資料**：JSON 匯出（`data/exports/`）、靜態 HTML 儀表板

## 隱私與倫理

- 全程非影像、非錄音偵測，不設鏡頭；個案僅以去識別化代號記錄。
- 部署前須取得長輩（或家屬）知情同意，並告知可隨時要求拆除。
- AI 產生的訪視紀錄僅為草擬稿，須由社區據點社工確認；高風險轉介評估仍屬社工專業判斷，系統不做醫療診斷。

## 展示與下載

- 線上展示（GitHub Pages）：https://tsengmo.github.io/group-e-community-activity-sensing/
- 下載最新版（APK／EXE）：https://github.com/tsengmo/group-e-community-activity-sensing/releases/latest
