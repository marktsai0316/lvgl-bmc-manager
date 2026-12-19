# lvgl-bmc-manager 軟體架構

2026-12-18 ｜ 設計草案 ｜ 對應 [開發計畫](../plan.md)

## v0.12 機櫃檢視

- `src/dashboard.inc` 透過 `snapshot11()` 取得已授權的裝置摘要。`src/rack.inc` 以 UUID 對應位置，沿用健康與離線狀態、詳情入口及監控更新流程。機櫃本身不建立網路連線。
- `src/rack.h` 定義 RackSlot。SQLite 的 rack_slots 以 UUID 為主鍵，rack 為 1–99，base 為最低 U，height 為連續高度。最高位置為 base + height − 1，最多 U42。
- `src/storage.cpp` 查詢時套用群組及子群組範圍。寫入時重新驗證全域 g 權限，以單一 SQL 敘述檢查裝置存在、排除自身並拒絕重疊。解除納管會一併移除位置。
- 啟動時為既有資料庫建立新表。還原時接受缺少 rack_slots 的舊備份，拒絕孤立或重疊的位置，失敗時回滾交易。

## v0.7 模擬韌體更新

模擬器啟動時以獨立臨時 RSA 2048 金鑰簽署 BMC 和 BIOS 測試清單。清單依序含元件、型號、三段版本、說明與映像 SHA-256，每行以 LF 結尾。金鑰在建立測試庫後刪除。首選套件時讀入測試公鑰，僅在受控的 Demo 暫存目錄中使用，不提供廠商信任保證。

Windows MinGW x64 優先使用 Git for Windows 附帶的 OpenSSL 4 DLL，其他環境使用 OpenSSL 開發套件。firmware.h 以 OpenSSL EVP 核對簽章、雜湊與數值版本。firmware_ui.inc 固定已驗證的記憶體內容及有序目標，先檢查全部再逐台更新。session.cpp 限制為已登入的本機 operator、回送端點、相符的 TLS 與 UUID，使用模擬器自訂 LabPush。每次寫入後重新 GET UpdateService，比對型號和版本。發生錯誤停止，未嘗試自動重送、降版或回滾。回應為同步模擬，沒有實際寫入 Flash。

## v0.6 單台設定

config_ui.inc 管理裝置選取、載入、草稿、差異及確認流程。每次以 UUID、端點、登入帳號綁定設定快照。由 GUI 執行緒保存 config_backup 及 power_log 稽核，背景工作與感測器、電源操作共用同裝置的互斥鎖。切換頁面不會自動送出草稿。

config_reader.inc 在 PATCH 前重新驗證 TLS、裝置識別及當前值，以 If-Match 限定資源版本。不使用無條件覆寫。BIOS 僅接受可寫的 Registry 列舉值，讀回 Settings 確認待生效值。config_json.inc 匯入受限於 256 KiB 及相同 UUID，差異畫面保留完整支援欄位快照供備份。帳號管理限可核對操作者身分的本機管理員，禁止修改自身，帳號集合分頁或超過 32 筆時停止。各資源間不具跨裝置交易保證。

靜態 IPv4 只修改目前連線介面。新端點只讀取公開 ServiceRoot，不轉送舊 Token。TLS 與 UUID 均符合時才更換本機端點，原排程的目標快照不跟著改動。無法驗證則保留原紀錄，重新探索並登入後再操作。模擬器利用兩個回送位址驗證此流程，測試模式下第二台故意回傳不同 UUID。

## v0.5 事件與通知

event_reader.inc 使用已登入工作階段建立獨立 HTTPS 讀取請求，從 EventService 的 ServerSentEventUri 接收 SSE，不需開啟外部回呼埠。每次讀取最多 6 秒，僅解析完整訊息，再重新連線。失敗立即以 Manager LogServices 補收，之後約每 30 秒重試。正常串流也定期核對日誌。最多四個事件背景工作。

event_store.inc 以 UUID、事件識別碼及來源時間去重，以來源資源及等級抑制 300 秒內重複通知。OK 在已通知的告警後產生恢復通知。感測器狀態變化也進入同一張 events 表。每小時分批清理超過 90 天的事件及超過 365 天的電源稽核。Ack 僅更新本機旗標。

event_ui.inc 在主執行緒更新 LVGL、查詢與輸出。notifications.cpp 管理 Windows 系統匣與提示音。delivery.cpp 以獨立 libcurl 連線傳送 HTTPS 或 SMTPS，不沿用裝置認證，不跟隨轉址。最多排隊 100 筆，退出時等待正在傳送的一筆，其餘不重送。

## v0.4 電源控制

power_ui.inc 產生有序的 UUID、端點與帳號快照。dispatch.inc 在 GUI 執行緒處理本機時間排程、以單調時鐘控制間隔。每次只派送一筆背景工作，同一工作階段的感測與控制以互斥鎖序列化。停止時等待已派送工作並取消後續項目。

power_redfish.inc 重新核對 TLS、UUID、唯一資源、標準 Action 路徑、支援值與狀態。每次最多一次 POST，成功後最多讀取四次，區分驗證成功、已接受但未驗證、略過與結果不明。沒有自動重送。BMC Reset 指 Manager 的 GracefulRestart。

power_store.inc 在原 SQLite 加入 membership、jobs、targets、power_log。每個排程與有序清單在同一交易寫入。先保存下次時間才排隊，避免重新啟動後重播。歷史紀錄含端點、帳號、工作編號、動作與結果，不保存密碼或 Token。稽核資料為一般本機紀錄，未提供防竄改或自動清理。

## v0.3 取樣與儲存

登入後由 Device 的 Reader 保留同一個 Redfish 工作階段。readings.inc 走訪 Chassis 與 Sensors，monitor.inc 限制最多四個背景取樣工作，每台裝置只允許一個。取樣完成後由主執行緒在同一筆 SQLite transaction 寫入 samples 與 alerts，依 limits 覆寫本機門檻。查詢範圍為左閉右開，裝置與感測器路徑隔離。重啟僅載入歷史，不自動登入。

Stop、重新登入、裝置移除、取樣錯誤或退出均會釋放工作階段。進行中的取樣完成後才釋放，登出採盡力而為。SQLite 查詢及 CSV 匯出仍在 UI 執行緒，大量資料可能造成操作延遲。後續可移至專用工作佇列。

## v0.2 實作狀態

目前 main.cpp 與 detail.inc 管理畫面，discovery.cpp 執行探索與 UUID 複核，session.cpp 負責單次工作階段，storage.cpp 將資料寫入 SQLite，並包裝 Windows Credential Manager / Linux Secret Service。WinSQLite3 與 libcurl 採用本機函式庫，JSON 解析沿用 cJSON，模擬器使用 Python 標準庫。以下多模組架構為後續目標。

登入按鈕只對本次探索到的相同 UUID 和端點生效。依序 POST SessionService/Sessions，持 Token 讀取根資源、Managers 集合及第一筆成員，以 DELETE 結束工作階段。資源連結僅支援同端點的相對路徑。背景工作回傳資料，LVGL 主執行緒更新畫面。單一登入作業執行中不允許離開詳情。應用程式尚無 RBAC 與遠端設定寫入功能。

## 部署與依賴

單一 C++17 桌面程式直接連線 BMC。Windows 10/11 使用 MSYS2 UCRT64 GCC，Ubuntu 使用 GCC，兩者共用 CMake + Ninja。以套件管理或 Git Submodule 固定相依版本。正式程式不依賴 Python。各平台須先驗證 LVGL 9.x 與 SDL2 後端的版本配對、輸入、縮放及中文顯示。

| 層次 | 目錄 | 責任 |
|---|---|---|
| 呈現 | src/gui/{screens,widgets,themes,fonts} | LVGL、SDL2、分頁、可重用清單及趨勢圖 |
| 協調 | src/app、src/scheduler | 命令派送、排程、取消、進度與資源互斥 |
| 裝置 | src/discovery、src/device、src/redfish | SSDP、身分比對、群組、能力清單、HTTPS 工作階段 |
| 功能 | src/{sensor,power,firmware,bios,network,account,kvm} | 各功能的讀寫、驗證與結果判定 |
| 事件 | src/event、src/notification | 訂閱、輪詢、去重、告警與通知 |
| 基礎服務 | src/database、src/security、src/platform/{windows,linux} | SQLite3、權限、密鑰庫、系統匣及外部瀏覽器 |

入口為 src/main.cpp。根目錄含 CMakeLists.txt、README1.md、LICENSE、plan.md。docs/ 規劃 architecture.md、build.md、user-guide.md、security.md。其他目錄為 cmake/、resources/{icons,languages,images}、third_party/、simulator/、tests/{unit,integration,performance}、scripts/、packaging/{windows,linux}、sbom/。這是預定結構，尚未建立程式骨架。

## 執行緒與資料流

1. SDL2 主迴圈處理輸入及繪圖，僅主執行緒呼叫 LVGL。清單採分頁或可見列重用。畫面發出命令後立即返回。
2. Controller 驗證操作人、群組範圍及目標能力，建立工作識別碼。探索與週期監控各自排程，透過有容量限制的佇列交付 std::thread 工作池。
3. libcurl + OpenSSL 處理 HTTPS，nlohmann/json 解析回應。背景工作只回傳資料快照、進度與錯誤。主執行緒依裝置與請求版本丟棄過期結果，合併連續感測器更新。
4. SQLite 由單一寫入執行緒批次提交。操作及稽核優先於歷史取樣。spdlog 診斷輸出遮蔽密碼、Token、Cookie 與含密鑰的網址。
5. 完全退出時停止派送、保存未完成工作並關閉工作階段。已交由 BMC 執行的工作可能繼續，重啟時先查明狀態。

## 探索與納管

使用者選擇網卡及授權範圍。在本地鏈路使用 SSDP；跨 VLAN 與未公告節點使用允許範圍內可路由的 Redfish HTTPS 查詢。檢查公告位址及重新導向是否仍在範圍內。無路由、防火牆阻擋或缺少管理服務時列出未驗證原因，不宣稱已找齊。

以 Redfish 服務根連結找到 Managers、Systems、Chassis 等資源，不假設固定裝置編號。區分管理服務、控制器與受管主機。優先比對有效 UUID，搭配序號及已信任身分。IP 僅為連線位置，識別碼缺失或衝突時要求人工核對。能力依實際資源與允許動作建立。

分開記錄納管狀態、連線可達性、TLS、認證、PowerState、Health 及最後成功時間。憑證失敗或拒絕登入不等於離線。BMC 在線時主機仍可關機。

## 建議預設值

| 項目 | 預設與處理 |
|---|---|
| 連線 / 請求 | 5 秒 / 15 秒，最多 16 個並行連線，代理關閉 |
| 重試 | 暫時性讀取失敗最多重試 3 次，退避等待。拒絕認證、憑證錯誤及結果未知的寫入不自動重送 |
| 探索 / 健康檢查 | 300 秒 / 30 秒，連續 3 輪無法連線判定離線 |
| 感測器 | 5 秒，錯開節點排程，同一輪未結束不重疊。缺值不補零 |
| 事件 | 優先使用 SSE，無需回呼端點。無法接收時每 30 秒輪詢。相同告警抑制 5 分鐘，恢復另行通知 |
| 保存期限 | 感測器 30 天、事件 90 天、稽核 365 天，分批清理 |
| 登入 | 閒置 15 分鐘鎖定，連續失敗 5 次暫時鎖定 |

## 身分與權限

首次建立應用程式管理員。本機登入使用 Argon2id 雜湊，OS 登入將系統身分對應至應用程式角色。兩者均與 BMC 帳號分開。支援自訂角色及群組範圍。

| 角色 | 預設權限 |
|---|---|
| Viewer | 總覽、感測器、事件查詢 |
| Operator | Viewer 加探索、裝置管理、電源及 KVM |
| Administrator | 全部操作，含韌體、BIOS、網路、帳號、認證、設定及稽核 |

命令執行時再次檢查權限，敏感操作重新驗證。Windows Credential Manager 或 Ubuntu Secret Service 經 libsecret 保存 BMC 密碼。SQLite 僅保留密鑰參照。找不到或無法解鎖密鑰庫時暫停需認證的工作。TLS 預設驗證憑證，優先使用 Redfish Session，Token 僅存記憶體。外部 KVM 不在網址夾帶密碼或 Token。

## 工作一致性與復原

- 批次操作確認時列出實際目標與差異。建議排程固定已確認的裝置清單，群組擴增不自動加入，執行前重新驗權。錯過的電源工作預設不補跑。高風險操作與批次操作須二次確認。
- 每台裝置使用互斥控制，更新韌體時禁止衝突的重啟、斷電與設定寫入。先核對型號、供電、版本、雜湊與簽章。雜湊不能證明來源。未確認信任來源時停止自動部署。
- 保存遠端工作識別碼，區分已接受、執行中、待重連、成功、失敗、結果未知。逐台驗證版本、設定或目標電源狀態。網路或韌體更新失敗時停止新派送，已開始者持續追蹤。
- 修改網路後驗證原裝置身分才更新 IP。共用密碼若僅部分變更成功，為成功節點建立獨立參照，保留其他節點原設定。
- SQLite 邏輯資料含裝置與端點、群組與標籤、角色與範圍、認證參照、取樣、事件、稽核、排程、逐台工作及韌體中繼資料。以裝置與時間索引歷史資料。還原後重新綁定密鑰，未驗證前暫停寫入排程。

## 驗證環境

simulator/ 使用 Python、FastAPI、JSON 設定及獨立 SSDP 回應模組，支援原生或 Docker。以不同識別碼和端點模擬登入、動態感測器、電源、韌體進度、事件及 BIOS。注入逾時、斷線、錯誤憑證、重複 UUID 與部分失敗。單元測試驗證資料解析與權限，整合測試驗證操作結果，效能測試量測佇列與儲存壓力。

待實測項目包括平台系統匣可用性、不同廠商 KVM 入口、韌體信任來源與大量節點保存成本。模擬結果不能取代實機相容性驗證。

## v0.7.1 本機認證

詳情頁查詢目前命名空間、Profile 與帳號的儲存狀態。新增或取代密碼前顯示已知共用裝置，確認後由背景登入程序呼叫 withPassword。留空只讀，明確輸入且要求儲存時，驗證成功才寫入。Forget password 僅刪除這筆系統認證。移除裝置不連帶清除共用密碼。Windows 認證測試由獨立程序按需執行，避免一般回歸測試寫入使用者認證庫。

## v0.8 Remote

每次僅處理 Power 選定的一台裝置。UI 驗證探索結果、端點、帳號及 Session，背景工作共用裝置鎖，重新檢查 TLS、UUID、管理員狀態和 Lab 能力。僅本機 01、02 提供模擬介面。VirtualMedia 動作與 Boot PATCH 使用共用版本號及 If-Match，回讀媒體和開機設定後才回報成功。失敗不重試。主執行緒負責更新 LVGL、寫入 Audit 及呼叫 SDL_OpenURL。

外部展示頁由模擬器在 127.0.0.1 動態 HTTP 埠提供，只顯示模擬畫面與本頁輸入，不接收 Token 或控制命令。管理 API 維持 HTTPS。映像為固定的 media.invalid 範例，沒有網路取檔功能。此實驗室介面不可直接套用至實機。

## v0.9 身分與資料流程

access09/users.txt 以四欄記錄主體、角色、群組與驗證資料。首次由工作區擁有者的 OS 身分建立全域管理員。系統登入使用 Windows SID 或 Linux UID。本機帳號經 OpenSSL Argon2id 驗證，使用 16 位元組隨機鹽、64 MiB、3 輪、1 lane 和 32 位元組結果，需 OpenSSL 3.2 以上。OS 模式不代替系統要求再次輸入 Windows 密碼。授權檔依賴 OS 檔案存取控制，與 SQLite 分離。管理工具僅接受全域 OS Administrator 新增帳號。

受限探索只重新驗證已授權 UUID 的已知端點。事件查詢先套用群組條件再分頁。已登入的群組失效或政策變更時關閉應用程式，派送前重新核對。電源、設定、韌體、媒體、儲存或刪除密碼及手動備份在本機登入模式下要求再次驗證。系統登入模式會重查程序身分及政策。既有 BMC 工作階段不等於應用程式授權。

備份使用 SQLite VACUUM INTO，檢查容量、完整性與資料表。還原至新的暫存庫，核對各表定義，拒絕非預期檢視和觸發器，以交易複製已知資料表，取消認證綁定並暫停排程，完成後才複製至不存在的目標。授權檔及認證庫均不隨庫還原。備份需要另行設定 OS 權限、保存及清理政策。

## v0.10 About 與語言

語系由 resources/languages 的 UTF-8 JSON 提供，缺詞時顯示英文。language.txt 只儲存使用者的語言選擇。主迴圈在 LVGL 事件回呼結束後重建畫面與字型，保留裝置連線。About 從建置標頭及執行期函式讀取版本，不查詢裝置。

## v0.10.1

src/about.inc 使用 LVGL 元件繪製圖示與六個分頁，切換分頁只重建內容區。SBOM 讀取執行檔旁的 sbom.cdx.json，限制 1 MiB，未提供時顯示提示。

## v0.11 Dashboard

src/dashboard.inc 從已授權的本機清單產生摘要，探索結果獨立顯示。每台取樣成功且工作階段有效時記為在線，取樣時無法連線或逾時記為離線，憑證錯誤、登入失敗或尚未取樣則為連線未知。健康採最近登入的管理控制器狀態與感測器的最高嚴重度，失去連線後顯示未知。頁尾時間為可見範圍最近一次成功取樣時間。

統計卡與篩選共用判斷式。側欄、各頁頁碼及篩選條件保留於工作階段。批次選取只保存 UUID，建立電源草稿前再次檢查權限並查回目前帳號及端點。離線測試使用 tests/dashboard_fixture.inc 替換資料來源與外部操作，覆蓋同一份 LVGL 畫面程式。

## v0.11.3 設定中心

preferences.h 定義 22 個欄位、預設值、範圍及權限。設定檔以帳號識別碼的十六進位字串分隔，僅保存選項索引。檔名編碼不提供保密性，資料目錄仍應以作業系統權限保護。沒有個人偏好時沿用既有 language.txt。啟動選項讀取 Windows 目前使用者的實際設定，載入偏好檔不會自行寫入登入啟動項。

settings.inc 編輯草稿。settings_runtime.inc 在 GUI 主迴圈重新驗證權限，載入語言資源並以暫存檔替換偏好。切換畫面時先刪除使用舊字型的物件，然後釋放舊字型。取樣間隔、資料保留及通知等偏好由各元件使用，背景工作的逾時與外部通道開關透過原子變數傳遞。

config_entry.inc 重新檢查裝置識別、帳號、端點及授權，然後交由既有的設定流程讀取。模擬開機操作使用獨立的單台目標，不覆蓋電源批次草稿。離線測試以模擬身分及測試資料夾驗證套用、重載、診斷匯出及目標隔離，不寫入 Windows 啟動項或實體 BMC。

## Dashboard 監控摘要（v0.11.1）

overview.inc 依 dashboard.inc 的授權摘要建立兩份互斥分類，先計數、後分頁。健康以 LVGL arc 分段呈現，電源以比例條呈現。各類別另列精確台數。event_store.inc 以裝置及群組關聯篩選通知事件，按序號倒序取三筆，畫面再以可見 UUID 核對。收到新告警或完成電源操作後，由 GUI 主迴圈更新摘要。

host_power.h 只接受本機會話所指的標準 Systems 集合和唯一成員，拒絕分頁或不明確的集合。登入時的唯讀查詢沿用既有 TLS 與工作階段。無法讀取時不推論電源狀態。上次讀值只留在記憶體，重新登入時覆寫，移除裝置時清除。

### v0.11.2 在線趨勢與裝置查詢

SQLite 的 online_slots 依 UUID 和 15 分鐘時段保留時間戳最新的連線結果。成功採樣記為在線，明確無法連線記為離線。查詢使用過去 24 小時（不含起點，包含現在），首尾可能為部分時段，因此最多 97 點。依目前仍納管的裝置及可檢視群組聚合。缺樣以 LV_CHART_POINT_NONE 留白，不延用上一筆。舊備份缺少此表時從空歷史開始。

裝置清單從授權後的完整快照先篩選、排序，再分頁。搜尋比對 ASCII 大小寫不敏感的子字串。群組以斜線為階層邊界。排序以 UUID 打破平手，缺值置末。首頁摘要不受清單條件影響。
