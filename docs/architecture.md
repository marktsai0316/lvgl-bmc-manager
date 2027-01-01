# LVGL BMC Manager 系統架構

> 適用於 v0.16.0-dev · 程式基準 [13d595b](https://github.com/marktsai0316/lvgl-bmc-manager/commit/13d595b) · 讀者為開發、測試與部署維護人員

LVGL BMC Manager 是一套在管理者電腦執行的桌面應用程式。它直接與 BMC 通訊，在本機保存設備清單、量測歷史與作業紀錄。理解整個系統的關鍵是區分三件事：**認得哪台設備、目前能否操作它、操作者是否有權這樣做**。三者分別由設備 UUID、登入後取得的功能與本機授權規則決定。

本文從執行中的程式出發。操作步驟見[使用手冊](BMC-Manager-v0.16-zh-TW.html)，後續規劃見[開發計畫](../plan.md)。

## 1. 系統邊界與部署

```mermaid
flowchart LR
    U[管理者] --> UI
    subgraph Desktop[管理者電腦]
        subgraph Manager[manager 行程]
            UI[SDL2 與 LVGL] --> Core[主迴圈與工作調度]
            Core --> Net[探索與工作階段]
            Core --> Store[本機資料存取]
            Core --> Policy[帳號與群組授權]
            Core --> Notify[通知派送]
        end
        Store --> DB[(SQLite)]
        Store --> Vault[作業系統認證庫]
        Policy --> Rules[本機存取規則]
        Net -. 展示模式 .-> Lab[回送位址模擬器]
    end
    Net -->|SSDP 與 HTTPS| BMC[BMC 管理網路]
    Notify -->|依設定啟用| Out[Webhook 或郵件服務]
```

圖中的方塊表示職責。`manager` 將介面、調度、通訊和儲存連結為同一個執行檔。Windows 的 `Demo` 負責啟動展示環境，`access_admin` 是獨立的權限管理工具。一般管理流程不依賴常駐的中央伺服器。

這個部署方式有兩項直接影響。

- **執行時間**。感測器取樣、事件輪詢與排程派送都依賴桌面主迴圈。縮到系統匣後仍可執行，完全退出後沒有背景服務接手。資料庫內有排程紀錄，不代表程式關閉期間會準時派送。
- **資料範圍**。不同工作區有各自的清單與歷史。兩台工作站即使連到同一台 BMC，也不能假設彼此的群組、機櫃位置、備份或認證會同步。

## 2. 設計理念與取捨

| 設計選擇 | 解決的問題 | 維護時要注意 |
| --- | --- | --- |
| 以 UUID 串接資料 | 位址變動時仍能辨識設備並保留歷史 | 執行寫入前仍須檢查目前端點與身分，不能只靠舊 UUID |
| 將設備資料與可呼叫的功能放在同一個 `Device` | 畫面能先顯示已納管設備，登入後再啟用操作 | 從資料庫載入的設備可能沒有任何可用回呼 |
| 主迴圈更新介面，背景工作處理慢速通訊 | 單台控制器延遲時仍能處理輸入與重繪 | 非同步結果可能晚於切頁、取消或權限變更 |
| 在查詢和執行階段限制範圍 | 避免從統計值、排程或位置資料越權取得資訊 | 隱藏按鈕只是介面提示，查詢與寫入也要各自檢查 |
| 分開保存業務資料與密碼 | 可以備份設備和歷史，同時讓作業系統管理密碼 | 換機還原後要重新確認認證是否存在 |
| 模擬器與實機共用部分通訊流程 | 可以重現錯誤與中斷，驗證 UI 如何處理結果 | 模擬器專用協定通過測試，仍不能推論特定廠牌支援該功能 |

## 3. 程式如何組成

### 3.1 編譯單元與模組關係

[CMakeLists.txt](../CMakeLists.txt) 決定哪些 `.cpp` 各自編譯。多數畫面及部分協定實作採用 `#include` 引入 `.inc`，在引入端的命名空間內編譯。下圖的實線表示直接或間接引入，虛線表示跨編譯單元的呼叫。

```mermaid
flowchart TD
    M[main.cpp] --> D[detail.inc]
    D --> Mon[monitor.inc]
    M --> Dash[dashboard.inc]
    M --> Batch[batch_login.inc]
    Dash --> Q[query112.inc / overview.inc]
    Dash --> R[rack.inc]
    M --> P[dispatch.inc / power_ui.inc]
    P --> Ops[event_ui / config_ui / firmware_ui / remote_ui / hardware_ui / led_page]
    P --> Solo[solo_ui.inc]
    M -. 探索 .-> Disc[discovery.cpp]
    D -. authenticate .-> S[session.cpp]
    Batch -. authenticate .-> S
    S --> Read[readings / event_reader / power_redfish]
    S --> Change[config_reader / remote_reader]
    S --> Look[hardware_reader / remote_support / firmware_reader]
    M -. 載入與保存 .-> DB[storage.cpp]
    R -. placeRack .-> DB
    DB --> Tables[event_store / power_store]
    DB -. 授權 .-> A[access.cpp]
```

例如 `rack.inc` 位於 `dash11` 內，能直接讀取儀表板的 `visible` 清單。這樣可以沿用既有篩選和選取狀態，但也形成隱含依賴。把該檔獨立編譯前，須先釐清誰提供可見設備、誰持有 LVGL 控制項，以及何時觸發重新整理。

### 3.2 主要介面與責任

| 模組 | 主要責任 | 與其他模組的關係 |
| --- | --- | --- |
| [main.cpp](../src/main.cpp)、[widgets.inc](../src/widgets.inc) | 啟動、輸入、畫面生命週期與事件迴圈 | 收取背景結果，調用各功能的輪詢函式 |
| [discovery.cpp](../src/discovery.cpp)、[discovery.h](../src/discovery.h) | 限定探索範圍、解析回應、確認服務根節點 | 產生 `Report` 與 `Node`，登入前可再次確認設備 |
| [manage.h](../src/manage.h)、[session.cpp](../src/session.cpp) | 定義 `Device`、建立已驗證的工作階段 | 將工作階段封裝在操作回呼中，供監控、電源及設定等模組使用 |
| [detail.inc](../src/detail.inc)、[solo_ui.inc](../src/solo_ui.inc) | 裝置畫面、登入表單與單機管理 | 從裝置畫面開啟的功能頁只處理該裝置，開啟前保留側欄頁面的選取與篩選，返回時還原 |
| [batch_login.inc](../src/batch_login.inc) | 以已儲存的密碼登入多台裝置 | 與單台登入共用 `authenticate()`，每台一次，失敗不重試 |
| [hardware_ui.inc](../src/hardware_ui.inc)、[led_page.inc](../src/led_page.inc) | 唯讀硬體清單與指示燈 | 沿用側欄頁面的裝置清單與篩選列 |
| [access.h](../src/access.h)、[access.cpp](../src/access.cpp) | 解析角色、動作權限與群組範圍 | 對清單、群組、作業與管理功能施加限制 |
| [storage.cpp](../src/storage.cpp) | SQLite、認證庫、快照與還原 | 提供查詢與寫入函式，亦引入事件及電源資料表實作 |
| [monitor.inc](../src/monitor.inc)、[event_ui.inc](../src/event_ui.inc) | 取樣、閾值狀態、事件與確認 | 透過設備回呼讀取，結果供歷史查詢及通知使用 |
| [notifications.cpp](../src/notifications.cpp)、[delivery.cpp](../src/delivery.cpp) | 桌面通知、系統匣及外部派送 | 桌面提示和外部收件端各有自己的執行條件 |
| [preferences.h](../src/preferences.h)、[settings_runtime.inc](../src/settings_runtime.inc)、[language.h](../src/language.h) | 偏好設定、執行期套用與語系資源 | 共用設定影響多個畫面，翻譯文字不作為資料識別碼 |

## 4. 執行模型與狀態所有權

啟動時，程式依模式選擇工作區，套用本機存取規則，開啟資料庫並載入設備。主迴圈持續處理 SDL2 輸入、執行 `lv_timer_handler()`、檢查政策與收取背景結果。正常退出時，程式等待未結束的作業、停止佇列、釋放工作階段，再關閉資料庫。

| 狀態 | 存放位置 | 有效期間 |
| --- | --- | --- |
| 探索結果 `Report` | 探索工作與主迴圈 | 反映一次探索，後續掃描可能產生不同結果 |
| 納管清單 `Inventory` | 記憶體中的 UUID 對照表、SQLite 的 `devices` | 持久化的是設備欄位，重新啟動後可載入 |
| 工作階段與回呼 | `Device` 中捕捉工作階段的函式物件 | 只在行程內有效，不能從 SQLite 重建已登入狀態 |
| 感測器工作與畫面選取 | `streams`、各畫面的 LVGL 物件 | 工作完成與畫面關閉可能發生在不同時間 |
| 設備位置 `RackLayout` | `rack_slots` 與畫面取得的快照 | 重新整理時根據可見設備重建顯示 |

`pollLogin()`、`pollStreams()`、`tickFeeds()` 與 `tickPower()` 把多種作業接回同一主迴圈。`std::async` 和 `future` 用於移出網路等待時間。同一工作階段的多個回呼共用互斥鎖，限制同時使用連線的操作。感測器輪詢另有最多四個進行中工作的限制，該限制只適用於取樣。

側欄頁面與裝置畫面使用同一組功能頁。側欄頁面負責多台裝置，從裝置畫面開啟時由 `openSolo04()` 鎖定單一目標，`restoreSolo04()` 在返回時還原。返回鍵與 Esc 一次只退一步。

**讀取可以中斷，寫入不行**。離開裝置設定頁時，`dropRead06()` 透過 `stopReading()` 讓背景執行緒中止之後的要求，並保留 `future` 直到工作結束。寫入期間 `busy11()` 會擋下離開，避免結果沒有人接收。新增寫入流程時要維持這個區分。

**新增背景功能時**，讓工作接收穩定的設備識別與必要參數，回傳資料或錯誤。主迴圈收件後再確認畫面仍存在、選取目標仍相符，最後更新元件。這可避免把已關閉對話框的指標交給尚未完成的工作。

## 5. 從探索到登入

```mermaid
sequenceDiagram
    actor U as 操作者
    participant M as 主迴圈與設備畫面
    participant D as 探索模組
    participant S as 登入與工作階段
    participant V as 系統認證庫
    participant B as BMC
    participant DB as SQLite
    M->>D: 在指定範圍探索
    D->>B: SSDP 或 HTTPS 探測
    D-->>M: Report 內的候選 Node
    U->>M: 選定設備並送出登入
    M->>S: authenticate
    opt 密碼欄空白
        S->>V: 依 profile 與 user 讀取
        V-->>S: 既有密碼或錯誤
    end
    S->>B: 再驗證服務根節點與登入資訊
    alt 驗證失敗
        S-->>M: 回報錯誤，保留原認證
    else 驗證成功
        opt 本次輸入新密碼且選擇儲存
            S->>V: 寫入新認證
        end
        S-->>M: 回傳具備操作回呼的 Device
        M->>DB: storeDevice 保存設備資料
    end
```

[login_password.h](../src/login_password.h) 的 `withPassword()` 定義讀寫次序。空白欄位只觸發讀取，若認證不存在即停止。輸入新密碼但關閉儲存開關時，該次登入不覆寫也不刪除舊值。要清除已保存的認證，需走 `forgetPassword()`。

除了手動登入，另有兩條路徑會使用已儲存的密碼。

- **批次登入**。使用者在已納管裝置頁選取多台並按下按鈕後，`signIn11()` 排入沒有有效登入且有已存密碼的裝置，`poll17()` 同時最多處理四台。每台只嘗試一次，完成時再核對端點、帳號與權限，條件改變就捨棄該次登入。
- **自動重新登入**。只有讀取感測器時登入檢查得到 HTTP 401，而且這次登入使用已儲存的密碼，才會在核對身分與憑證後重新登入。密碼被拒就停止。排程不會自動登入。

認證鍵由前綴、`profile`、`user` 組成。若兩台設備使用相同的鍵，變更其中一台保存的密碼也會影響另一台下次的空白登入。需要隔離時，應採用不同的設定檔名稱。Windows 使用 Credential Manager，Linux 使用 libsecret。認證庫無法使用時，畫面應區分讀取失敗與 BMC 拒絕登入。

## 6. 監控、歷史與告警

### 6.1 同一台設備的三種觀測

| 問題 | 資料來源 | 判讀限制 |
| --- | --- | --- |
| 現在能否通訊？ | 探索結果、工作階段與近期取樣結果 | 曾納管不代表現在連線正常 |
| 哪個感測器異常？ | [readings.inc](../src/readings.inc) 讀值、`limits`、`samples`、`alerts` | 必須同時保留感測器識別、單位與觀測時間 |
| 控制器記錄了什麼？ | [event_reader.inc](../src/event_reader.inc) 與 [event_store.inc](../src/event_store.inc) | 控制器事件與本機閾值轉換有不同來源，確認事件不能代替重新取樣 |

感測器畫面透過 `Device.sample` 取樣。取樣失敗以 `SampleError` 或 `Unreachable11` 帶回錯誤碼與路徑，由 `logSampling()` 寫入稽核。BMC 拒絕單一請求但工作階段仍有效，或讀取逾時，都只略過該輪，連續三輪才停止。送出開關機或重新啟動後的 2 分鐘內，逾時只略過並記入稽核，不計次數，HTTP 401 與 403 不適用。主迴圈收取結果，更新記憶體中的最新讀值，並經儲存模組維護歷史。儀表板與機櫃檢視消費已有狀態，切換畫面無須另建一組設備連線。機櫃顯示時先判斷離線，再使用健康狀態，避免把舊的正常讀值當成當下狀態。

### 6.2 Online Trend 如何計算

[sensors.h](../src/sensors.h) 將時段定為 900,000 毫秒，即 15 分鐘。`observe112()` 以 `(uuid, slot)` 為主鍵，只有時間較新或相同的觀測才能更新該筆資料。查詢取最近 24 小時，依目前仍納管的設備和目前群組範圍過濾，再逐時段加總 `online`。

例如 A 在 10:02 在線、10:11 離線，B 在 10:08 在線。10:00 這一格對兩台設備各取最後一次觀測，合計為 **1 台在線**。若下一格完全沒有觀測，查詢保留 `-1` 表示缺值。這條曲線呈現各時段觀測到的在線台數，不能直接換算成設備可用率。24 小時視窗兩端可能各含部分時段，因此結果陣列預留 97 個位置。

## 7. 機櫃配置如何跨越多個模組

[群組與作業儲存](../src/power_store.inc) 中的 `membership` 描述設備屬於哪個管理群組。[rack.h](../src/rack.h) 的 `RackSlot` 描述實體位置。兩者共用 UUID，改變位置不會自動調整權限。

1. **讀取**。`rackLayout()` 將 `rack_slots` 與 `devices`、`membership` 關聯，依操作者可見範圍回傳位置。限制群組的帳號看不到其他群組占用的 U 位。
2. **呈現**。[rack.inc](../src/rack.inc) 把每台設備展開到占用的 U 位。左欄從 42U 到 22U，右欄從 21U 到 1U。若起點為 20U、高度為 4U，便占用 20–23U。跨欄顯示仍只有一筆位置紀錄。
3. **授權**。畫面先確認設備仍可見，`canEditRack()` 需要 `v` 和 `g`。`Grant::can()` 對非全域帳號排除 `g`，儲存函式還會執行 `require('g')`。
4. **寫入**。`placeRack()` 在同一個 SQL 陳述式中檢查設備是否存在，以及同櫃其他 UUID 是否重疊。資料表限制櫃號為 1–99，最低位置為 1U，最高位置 `base + height - 1` 不得超過 42U。
5. **衝突與移除**。若另一台已占用 23U，上述 4U 配置會被拒絕，原位置保留。`unplaceRack()` 只移除位置。解除納管則同時清除該設備的機櫃紀錄。

**設計取捨**。畫面只知道可見的占用情況，因此不能自行宣告空白列可用。最後的衝突檢查採用完整位置表，也可防止使用過期畫面覆蓋其他配置。

## 8. 有副作用的操作

電源、設定、韌體和遠端功能共用設備身分及工作階段，但各自有不同的完成條件。接到 HTTP 回應、確認動作生效、完成整批作業，應分開判斷。

| 操作 | 執行路徑 | 失敗與支援邊界 |
| --- | --- | --- |
| 電源與排程 | [dispatch.inc](../src/dispatch.inc) → `Device.power` → [power_redfish.inc](../src/power_redfish.inc) | 派送前重新比對權限、UUID 對應的端點、帳號、登入及探索狀態。目標變更會跳過，背景工作異常可記為 `Unknown` |
| 指示燈 | [detail.inc](../src/detail.inc)、[led_page.inc](../src/led_page.inc) → `Device.indicate` → [led_redfish.inc](../src/led_redfish.inc) | 與電源使用相同的權限與派送前檢查。先寫主機資源，讀回未改變時改寫同一台主機的機箱，拒絕存取時停止。有 ETag 時附上 `If-Match`，主機資源讀回相符才記為 `Verified`，其餘記下狀態碼與訊息代碼 |
| 單台設定 | [config_ui.inc](../src/config_ui.inc) → `Device.configure` → [config_reader.inc](../src/config_reader.inc) | BIOS、網路、帳號與時間各自有讀寫規則，每次一項，送出後讀回。BIOS 只開放能確定合法值的項目。密碼不寫入備份、稽核或匯出檔。變更管理位址會影響後續連線，須在新端點核對設備身分 |
| BMC／BIOS 韌體 | [firmware_ui.inc](../src/firmware_ui.inc) → [firmware.h](../src/firmware.h) → `Device.firmwareCall` | 目前只對指定實驗環境建立派送回呼，未提供實機刷寫介面。實機可透過 `Device.detect` 唯讀偵測更新能力 |
| 遠端主控台與虛擬媒體 | [remote_ui.inc](../src/remote_ui.inc) → `Device.remote` → [remote_reader.inc](../src/remote_reader.inc) | 依賴模擬器的 OEM 欄位、固定路徑與範例映像，不能當成通用 KVM 或實機掛載功能 |
| 遠端功能偵測與單次開機 | [remote_ui.inc](../src/remote_ui.inc) → `Device.remoteSupport`、`Device.setBoot` → [remote_support.inc](../src/remote_support.inc)、[boot_redfish.inc](../src/boot_redfish.inc) | 偵測只讀取。單次開機送出前核對狀態，送出後讀回，不重新啟動主機，已有永久覆寫時不變更 |
| 硬體清單 | [hardware_ui.inc](../src/hardware_ui.inc) → `Device.hardware` → [hardware_reader.inc](../src/hardware_reader.inc) | 唯讀，結果只留在記憶體 |

### 8.1 電源作業的兩個時間點

建立作業時，`jobs` 保存動作與時間，`targets` 保存目標及當時的端點和帳號。到期時，[dispatch.inc](../src/dispatch.inc) 重新判斷目標是否適用，先記錄派送，再逐台交給背景工作。相同作業尚在執行時，重疊的觸發會跳過。結果可從 `power_log` 追查。

選取裝置時，`Device.powerOptions` 讀取 BMC 公告的動作，畫面只啟用所有選取裝置共有的動作。送出後由 `Device.powerState` 每 3 秒讀回一次，開機與關機最多 3 分鐘，重新啟動最多 5 分鐘。確認前記為 `Accepted`，確認後補記 `Verified`。

若送出後連線中斷，控制器可能已執行操作。處理不明結果時應先重讀狀態，尤其不能將重新開機視為可無條件重送的請求。

### 8.2 韌體派送的停止條件

`fw::run()` 前的映像載入流程透過 OpenSSL 驗證清單簽章，並核對映像的 SHA-256。開始派送後有兩輪檢查。

- 第一輪先讀取**全部目標**的型號與版本。任一型號不符、版本格式不明、降版或重裝，都會在首台送出前中止。
- 第二輪依序處理每台設備。送出前重查一次，送出後再讀型號與版本。只有兩者皆符合預期才進入下一台。

任一步驟拋出錯誤便停止後續派送。若第二台失敗，第一台可能已更新成功。這是逐台驗證和停止機制，沒有跨設備的整批回滾。

## 9. 資料保存、安全與還原

### 9.1 主要資料關係

```mermaid
erDiagram
    devices ||--o| membership : "群組與標籤"
    devices ||--o| rack_slots : "機櫃位置"
    devices ||--o{ samples : "感測器歷史"
    devices ||--o{ online_slots : "在線觀測"
    devices ||--o{ events : "控制器事件"
    jobs ||--o{ targets : "作業目標"
    jobs ||--o{ power_log : "執行紀錄"
    devices ||--o{ targets : "建立時的設備"
```

此圖描述邏輯關係。作業目標包含建立當時的資料，執行時仍可能找不到原設備。不要把圖中的連線視為 SQLite 已設定的外鍵或連鎖刪除規則。

### 9.2 三層不同的信任判斷

- **誰在使用桌面程式**。`access09::Grant` 結合角色、動作與範圍。群組 `Lab/A` 涵蓋 `Lab/A/One`，不涵蓋 `Lab/AB`。主迴圈定期檢查政策與受限範圍變更，條件改變時結束本次執行，避免繼續沿用舊授權。
- **目前連到哪台設備**。探索所得端點仍需經 HTTPS 與 `verifyRoot()` 核對。實機由管理員確認指紋，展示環境使用測試 CA。兩者不可互相替代。
- **由人確認的憑證**。[trust.cpp](../src/trust.cpp) 依端點保存已確認的公鑰。端點有紀錄時，探索與工作階段以 `trust::find()` 取得公鑰，改以 `PINNEDPUBLICKEY` 比對，並停用憑證鏈與名稱檢查。兩者必須一起設定，不可只停用檢查。沒有紀錄時維持原有驗證。`trust::inspect()` 只完成 TLS 交握，不可用來傳送資料。
- **設備允許什麼動作**。BMC 接受的帳號、Redfish 資源與設備能力決定實際可執行項目。本機管理者權限無法替代設備端授權。

### 9.3 資料庫生命週期

正常模式使用 `devices.sqlite`，展示模式使用 `lab.sqlite`。備份名稱以 `devices-` 或 `lab-` 區分來源。`snapshot09()` 與 `restore09()` 負責資料庫快照與還原，系統認證庫中的密碼不隨快照搬移。快照仍含設備位址、帳號、作業及設定紀錄，應按管理資料保護。

啟動時指定 `--restore`，若目標資料庫已存在或備份名稱與模式不相符，程式會拒絕還原。還原先建立暫存資料庫，檢查來源結構與資料表，再將成功建立的資料庫複製到目標路徑。排程在程式重新開啟後一律暫停，須重新核對。相容舊版備份時，允許缺少 `online_slots`、`rack_slots`、`managers`、`names`、`hosts`、`macs` 或 `details`。因此還原後清單存在但機櫃空白，可能只是來源備份沒有位置資料。

## 10. 維護與驗證

### 10.1 修改功能時從哪裡開始

| 需求 | 先追查的路徑 | 最容易遺漏的情境 |
| --- | --- | --- |
| 新增設備讀值 | `sensors.h` → `readings.inc` → `monitor.inc` → `storage.cpp` → 畫面 | 缺值、單位不同、設備離線與舊資料庫 |
| 新增批次操作 | `manage.h` → `session.cpp` → 調度與操作畫面 → 稽核 | 排程到期前帳號、端點或群組已改變 |
| 增加位置欄位 | `rack.h` → `storage.cpp` → `rack.inc` → 備份還原 | 可見範圍以外的衝突及舊版快照 |
| 變更語系或設定 | `resources/languages/` → `language.h` → `settings.inc` 與使用畫面 | 翻譯後文字長度、重新載入與取消未套用變更 |

### 10.2 測試能證明什麼

下表列出現有 CTest 入口與對應程式，供修改後選擇回歸範圍。

| CTest 名稱 | 可追查的測試 | 主要驗證對象 |
| --- | --- | --- |
| `login_policy` | [login_password.cpp](../tests/login_password.cpp) | 空白讀取、驗證和儲存的順序 |
| `access_policy` | [access_check.cpp](../tests/access_check.cpp) | 帳號、權限與群組邊界 |
| `dashboard_offline`、`inventory_load` | [inventory.cpp](../tests/inventory.cpp)、[test_inventory.py](../tests/test_inventory.py) | 離線清單、趨勢、機櫃限制與資料載入 |
| `integration` | [test.py](../tests/test.py) | 主程式與本機模擬器的整合行為 |
| `firmware`、`remote` | [test_firmware.py](../tests/test_firmware.py)、[test_remote.py](../tests/test_remote.py) | 模擬環境中的派送、失敗處理與遠端操作 |
| `tls_name` | [tls_name.cpp](../tests/tls_name.cpp)、[test_tls_name.py](../tests/test_tls_name.py) | 憑證名稱與連線位址不同時的核對、錯誤名稱與格式不符 |
| `trust` | [trust.cpp](../tests/trust.cpp)、[test_trust.py](../tests/test_trust.py) | 未確認時拒絕、確認後登入、紀錄損壞、憑證更換後在送出密碼前拒絕 |
| `discovery` | [discovery.cpp](../tests/discovery.cpp)、[test_discovery.py](../tests/test_discovery.py) | 多個位址沒有回應時的耗時、結果順序、重複識別碼與取消 |
| `sensors` | [sensors.cpp](../tests/sensors.cpp)、[test_sensors.py](../tests/test_sensors.py) | 感測器分頁、上下限、未安裝、狀態代碼與升級後的歷史 |
| `ui_languages` | [ui_check.cpp](../tests/ui_check.cpp) | 六種語言的介面、文字長度、對比與資源檢查 |
| `sbom` | [test_sbom.py](../tests/test_sbom.py) | 隨附檔案、元件登錄與授權文件是否一致 |

已完成建置時，在專案根目錄執行 `ctest --test-dir build --output-on-failure`。Windows 認證庫的實際讀寫另見 [test_vault.py](../tests/test_vault.py)。登入邏輯測試不會證明目前 Windows 使用者能讀寫認證庫。模擬測試也不涵蓋實體管理網路的多播傳遞、特定 BMC 的 Redfish 差異或硬體更新行為。
