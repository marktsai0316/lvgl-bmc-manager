# lvgl-bmc-manager 0.16.0-dev

以 C++17 與 LVGL 製作的 Redfish BMC 桌面管理程式，提供探索、納管、感測器監控、硬體清單、事件、電源與排程、裝置設定、指示燈與機櫃檢視。第一次使用請先看「Windows 展示」和「裝置納管」。各版變更見 [CHANGELOG.md](CHANGELOG.md)，程式架構見 [docs/architecture.md](docs/architecture.md)。

## v0.12 機櫃檢視（Rack View）

1. 初次練習可執行 Windows 套件中的 Demo.exe，在探索頁登入並納管兩台模擬設備。機櫃預設沒有配置，已納管設備才會出現在清單。
2. 在左側開啟「機櫃檢視」，先選設備，再選機櫃（1 至 99）。選取已配置的設備會切到它原來的位置。
3. 點選空位 U20，將「設備高度」設為 4U，按「儲存位置」。設備會占用 U20 至 U23。左欄顯示 U42 至 U22，右欄接續 U21 至 U1，兩欄屬於同一座機櫃。
4. 嘗試將第二台放在同一櫃 U22，應提示位置已被占用。改放 U24 即可。移動設備時直接儲存新位置，發生衝突時原位置會保留。
5. 點選設備所在的任一列開啟詳情。健康狀態沿用 Dashboard 的監控結果，未取樣時顯示未知。移除位置只會解除配置，設備仍在納管清單。

只有具全域群組管理權限（g）的帳號可以配置位置。其他使用者依檢視權限看到設備與占用 U 數，空白列可能對應未授權設備。機櫃位置保存在本機 SQLite，隨庫存備份及還原，不會寫入 BMC。

![繁中機櫃檢視，使用模擬資料](docs/rack-zh-TW.png)

完整操作步驟請參閱 v0.16 繁體中文手冊（[PDF](docs/BMC-Manager-v0.16-zh-TW.pdf)／[離線 HTML](docs/BMC-Manager-v0.16-zh-TW.html)）。第 11 節示範機櫃檢視、設備配置與位置衝突排除。舊版的 R7 與 v0.12 手冊仍留在 docs，只適用當時的版本。

## Dashboard 監控摘要（補齊 v0.11.1）

- 首頁顯示最近 24 小時的在線台數。每 15 分鐘取各裝置最後一次明確結果，僅計入有取樣的裝置。空白表示沒有資料，0 表示有取樣但無裝置在線。升級前的歷史不回填。
- Devices 可輸入 IP、主機名稱或 UUID，配合群組（含子群組）及健康狀態縮小結果。連線狀態與硬體清單相同，可使用時顯示就緒，否則顯示原因，例如尚未登入。點欄名切換排序方向，重設可回到全部裝置的第一頁。變更搜尋或篩選會清除批次勾選。
- 在裝置詳情頁按「重新命名」可自訂名稱，留白則恢復 BMC 回報的名稱。已探索但尚未納管的裝置也能命名，納管後沿用。憑證待確認或已取消確認的裝置不能命名，須先確認指紋。名稱只存在本機，依裝置 UUID 記錄，清單、搜尋與機櫃都會使用。從清單移除裝置或取消憑證確認時會一併刪除名稱。
- 首頁的健康圓環圖與主機電源分布依目前權限下的全部納管裝置計算，不受下方清單捲動影響。首頁一次顯示 3 台，Monitoring 8 台，Devices 與 Discovery 一次顯示 10 台，超過時拖曳清單右側捲軸或用滑鼠滾輪捲動，下方顯示目前範圍與總數。Power、Groups、Schedules、Remote console 與 Firmware 的清單也相同，一次顯示 9 列。
- 最新告警按本機收到的順序列出最近 3 筆符合通知規則的警告、嚴重或恢復事件。點選告警區開啟 Events，查閱完整時間與訊息。
- 主機電源取登入時讀到的單一 Redfish ComputerSystem 狀態，登入期間每次讀取感測器時一併更新，從本程式操作電源後也會立即更新，外部開關機會在下一次取樣反映。登出、離線或停止輪詢後，只保留最後已知狀態，清單以灰色顯示。讀不到、過渡中或有多個主機時歸為未知。BMC 在線不代表主機開機。
- 離線檢查可執行 ui_check.exe --preview 與 inventory_check.exe --dashboard。後者使用記憶體 SQLite、臨時權限檔及模擬 Redfish 回應，不啟動探索。

## v0.11.3 Settings 設定中心

側欄 Settings 管理本機偏好。跨頁編輯會保留草稿。套用後儲存並留在目前頁面，確定會儲存並關閉，取消捨棄尚未套用的內容。還原預設值需再按套用或確定，既有裝置、認證和資料庫不受影響。

- 一般及顯示支援語言、深淺主題、溫度、時間、視窗尺寸、側欄、表格字型和離開確認。Windows 最小化後預設留在工作列。開啟「最小化至系統匣」後會改為隱藏視窗，點系統匣圖示還原。登入時啟動預設關閉，僅限使用預設資料目錄、系統登入與本機模擬模式的全域管理帳號設定。
- 一般頁的「儲存資料夾」指定匯出檔案的位置，包含事件 CSV / JSON、感測器 CSV、BIOS JSON 與 diagnostics.txt，預設為資料目錄。Compare JSON 也從這裡讀取 bios-import.json。資料夾不存在或無法寫入時顯示原因，不會改存到別處。資料庫、備份與除錯紀錄固定存於資料目錄。
- 探索及監控可調整自動探索、逾時、取樣間隔、感測器歷史保存天數。模擬模式依啟動參數決定，預設掃描範圍可在此修改，本次執行的範圍可在 Discovery 頁變更。「顯示製造商 / 型號」預設關閉，開啟後探索裝置頁多一欄。溫度偏好只影響顯示，CSV 和資料庫沿用原單位。12 小時制套用於首頁及圖表，排程輸入仍採 24 小時制。
- 通知開關可篩選既有的桌面、聲音、郵件及 Webhook 通道。外部通知仍需既有環境變數、權限及非模擬環境。安全頁可設定閒置退出並前往裝置認證管理。TLS 憑證來源由啟動環境提供。
- 使用者管理顯示身分、角色及群組。全域管理帳號可檢視規則，新增帳號仍使用 access_admin。資料庫頁提供每日備份開關、手動備份及啟動還原指引。過期資料沿用自動清理流程。
- 進階頁可啟用簡要除錯紀錄，或將版本、平台及語言匯出到儲存資料夾的 diagnostics.txt。ui_check.exe --preview 可離線產生 settings-zh-TW.bmp。
- 遠端裝置設定從側欄 Configuration 或 Devices → 裝置詳細資訊 → Configuration 進入。側欄 Configuration 的清單點選尚未登入的裝置會開啟登入畫面，登入後回到清單。Boot once 會開啟 Remote console 頁的同一台裝置，須重新讀取及確認。
- 側欄 Inventory 先列出裝置與其群組、標籤，再以唯讀方式列出單一裝置的硬體，包含型號、規格、序號與狀態。需先登入該裝置，點選尚未登入的裝置會開啟登入畫面，登入後回到 Inventory。按 Open 讀取，按 Read again 更新，點選一列可在下方查看完整內容。內容只留在記憶體，不寫入資料庫。

## 應用程式圖示

Windows 的 manager.exe 和 Demo.exe 內嵌 resources/icons/app.ico（16、24、32、48、64、128、256 px）。SDL 視窗、Dashboard 和 About 使用相同設計的 64 px BGRA 點陣圖。另提供 app.svg 及透明背景的 1024 px app.png。

一般建置直接使用已產生的圖示。若要調整設計，在 resources/icons 內修改 generate.cpp 的幾何與配色，以 C++17 和 zlib 編譯並在同一目錄執行產生器，然後重新建置專案。

## v0.11 Dashboard

- Dashboard 僅統計授權範圍內已納管裝置。首次使用可從 Discovery 選擇裝置並登入納管。Discovery 狀態欄的 Signed in（綠色）表示已納管且目前登入有效，Managed（藍色）表示已納管但尚未登入、登入已失效或離線，Discovered（灰色）表示尚未納管。既有的自動探索仍在背景執行。
- 點擊統計卡開啟 Devices 並套用篩選。連線與健康分開計數，同一台可能同時在線且嚴重異常。未知卡表示健康未知，連線未知數另列於頁尾。
- 在 Dashboard 或 Devices 清單點選尚未登入的裝置會開啟登入畫面，登入成功後留在裝置畫面。未登入時，這兩頁的最右側會顯示 Sign in 按鈕。已登入的裝置開啟詳情時不顯示登入表單，只列出認證設定檔與使用者名稱。要更換帳號、更新或刪除已存密碼時，按 Change account or password。
- 裝置畫面是單機管理的起點。上方按鈕可開啟 Sensors、Inventory、Power control、Locator LED、Configuration、Remote console、Firmware 與 Events，只處理這一台，沒有權限的功能不顯示。按 Back 回到裝置畫面，再按一次回到原來的清單。尚未登入時先登入，成功後直接開啟該功能，Sensors 與 Events 不必登入。同時管理多台時，從側欄開啟各功能。
- 各頁的 Back 都在左上角，一次只退一步。審核或輸入步驟先回到編輯，單機管理的功能頁回到裝置畫面，側欄頁面中選取的裝置回到該頁的裝置清單。寫入裝置設定等操作完成前不能離開，讀取時可以離開。按 Esc 等同 Back。
- 在 Devices 點選加號可跨頁選取。有管理與認證權限的帳號可按 Sign in to selected，以各裝置已儲存的密碼登入選取的裝置。每台只嘗試一次，失敗不重試，結果顯示在清單下方並記入 Audit。沒有已儲存密碼的裝置要逐台登入。
- 具電源權限的帳號按下「批次電源控制」（Batch Power Control）只會帶入目標清單，仍須選擇動作、審核及確認。不同篩選條件會清除原選取。
- 裝置清單將名稱、IP 位址與登入帳號放在同一欄，第一行為名稱，第二行為「IP / 帳號」。Discovery 與 Events 沒有帳號資料，只顯示名稱與位址。
- Monitoring 點選裝置可查看感測器歷史，尚未登入的裝置則開啟登入畫面，登入成功後直接進入該裝置的感測器清單，按 Back 則回到 Monitoring。離線查看歷史可在登入畫面按 Sensors。清單的連線狀態與 Devices、Inventory 相同，會顯示就緒或無法使用的原因。CPU 溫度取可識別 CPU 感測器最高值，風扇取最低轉速。主機電源隨取樣更新，灰色表示最後已知狀態。缺值以橫線表示。
- ui_check.exe --preview 會以記憶體模擬資料驗證介面並輸出 dashboard-zh-TW.bmp 及 about-zh-TW.bmp，無需連線。

## v0.10.1 About

側欄 About 開啟 960 x 640 視窗，分為總覽、系統資訊、元件、授權、SBOM 與更新。SBOM 顯示各元件的版本、授權與檔案的 SHA-256，資料來自建置或打包時產生的清單，不會重新計算或比對檔案。第三方授權按鈕開啟 licenses 資料夾。使用 ui_check.exe --preview 可將離線繪製的繁中總覽儲存為 about-zh-TW.bmp。

## v0.10 About 與語言

側欄 About 顯示版本、建置日期、Git 提交、執行環境及主程式授權狀態。複製資訊僅包含這些資料及元件版本。檢查更新會手動開啟 GitHub Releases，不會安裝更新。建置目錄與 Windows 套件都附有 licenses 與 sbom.cdx.json，`licenses/THIRD-PARTY.txt` 列出第三方元件、授權與原始碼位置。

SBOM 與授權文件由 `cmake/sbom.py` 在建置時產生。新增或更換 DLL 時，在 `cmake/components.json` 登錄元件，並把授權原文放進 `resources/licenses`。打包後執行 `python cmake/sbom.py --check 套件資料夾`，有缺漏會列出並回傳錯誤。

從 Settings → General → Language 選擇系統語言、英文、繁中、簡中、日文、韓文或法文。介面文字與訊息都已翻譯，BMC 提供的名稱、訊息與代碼保留原文。中日韓文需安裝對應系統字型，法文的重音字母使用隨附的 `resources/fonts/Montserrat-Medium.ttf`（SIL OFL 1.1，授權見同資料夾的 OFL.txt）。執行 ui_check.exe 可離線驗證六種語言及 About 畫面。

## v0.9 權限及備份

第一次開啟新資料目錄時，程式將目前 Windows SID 或 Linux UID 登記為該工作區的 Administrator。更新舊版請先備份，再由預定管理員首次啟動。預設 Windows 目錄為 `%APPDATA%/LVGL/BMCManager`。若有指定 BMC_DATA_DIR，請使用該目錄。角色及群組顯示在左側。BMC 的 operator 帳號與應用程式角色分開。

**信任邊界**　這是桌面應用程式內的權限檢查。資料目錄、資料庫和 access09 目錄須由可信任的 OS 帳號管理，禁止其他人修改授權規則或替換目錄。可直接存取資料庫或以相同系統身分執行其他程式的人仍可接觸資料。不要將同一 Windows 帳戶交給不可信的使用者共用。刪除整個 access09 目錄會觸發首次建立流程。

關閉管理程式後，在 Windows 套件資料夾用 PowerShell 執行以下範例。請先在 Groups 將要顯示的裝置指派至 Lab/Rack1，再新增受限帳號。

```powershell
$dir = Join-Path $env:APPDATA 'LVGL/BMCManager'
.\access_admin.exe
.\access_admin.exe $dir local:reader Viewer Lab/Rack1
.\manager.exe --local reader
```

access_admin 不帶參數只顯示系統身分。全域 OS 管理員可新增 local:名稱 或 os:SID，指定角色及單一群組子樹。全域範圍填 `"*"`。本機密碼請在工具提示時輸入兩次，限 12–128 個可列印 ASCII 字元，登入時按 Enter 送出。管理員可在程式關閉時編輯 access09/users.txt 調整角色、範圍或移除一整列撤銷帳號。請保留可登入的 OS 管理員。帳號重複或格式錯誤會拒絕登入。不可公開或提交這個檔案。

| 角色 | 操作 |
|---|---|
| Viewer | 已納管清單、歷史感測器、事件查詢 |
| Operator | Viewer 加探索、手動輸入 BMC 密碼登入、管理裝置、電源、指示燈、KVM、事件確認與匯出 |
| Administrator | 包含設定、韌體、媒體、開機、認證、群組與稽核。群組限定時仍禁止共用認證、跨群組管理、刪除裝置、排程、稽核和備份 |
| Custom:vdmp | 自訂權限範例。v 查閱、d 探索、m 納管與匯出、p 電源與指示燈、k 主控台、c 設定與媒體、f 韌體、s 共用認證、g 群組、a 稽核與備份。須含 v。需登入 BMC 的動作也需要 d 和 m |

群組比對區分大小寫。規則中的路徑不含空格。受限使用者只對已納管且在授權群組及目前網段內的端點重新驗證，不能列舉其他群組。管理整個網段的 CLI 探索需要全域 d。修改權限後請重新登入。

### 備份及還原

全域具 a 權限者開啟既有庫時每天自動備份一次（UTC 日期）。側欄 Audit → Backup inventory 可手動建立。Audit 清單可依文字、裝置、群組、結果與時間篩選，結果分為成功、尚未確認、失敗或停止、已略過與其他。全域具 a 權限者可按 Clear 清除符合篩選條件的稽核紀錄，確認後先備份資料庫再刪除，備份失敗時不刪除。每次清除都會留下 Clear audit 紀錄，此紀錄無法用 Clear 清除。快照留在資料目錄，請另行保護及安排保留期限。備份含管理資料、帳號、事件、歷史與群組，不含系統認證庫或 access09 規則。檔案沒有加密或簽章，僅可使用可信來源的備份。

1. 關閉所有使用中程式，保留原始庫及其 SQLite 附屬檔。建議在獨立測試目錄演練。還原不覆蓋現有資料庫。
2. 將完整備份放入對應資料目錄。執行 `.\manager.exe --lab --restore lab-manual-時間戳.sqlite`，將檔名換成實際名稱。正式管理庫需指定原先核准的 --scope，使用 devices- 開頭的備份。
3. 還原會清空裝置的 Profile 和帳號綁定，停用所有排程。重新驗證裝置及登入後，逐項檢查並核准排程。失敗時檢查資料目錄是否留下 .restore- 暫存庫。

**版本相容**　舊資料庫與舊備份可由新版沿用。v0.14 新增了資料表，開啟過的資料庫及其備份無法再由 v0.13.0-dev 及更早的版本備份或還原。需要保留退回舊版的可能時，請先關閉程式並複製整個資料目錄，再啟動新版。

測試指令與結果見 [v0.9 測試紀錄](docs/validation-0.9.md)。

## v0.8 Remote 本機展示

1. 解壓完整 Windows 套件，執行 Demo.exe。以 operator 與畫面當次密碼登入 Lab BMC 01 或 02，返回清單。
2. 從側欄開啟 Remote console，在裝置旁按 Open，程式會讀取支援功能與目前狀態。按左上角的 Back 可換另一台。03 至 10 不支援。
   實機模式會列出已納管裝置，按 Open web page 以瀏覽器開啟該台的 BMC 網頁，登入後使用網頁內建的遠端主控台。不必先在本程式登入，但需要主控台權限，每次開啟都記入稽核。網址只含 BMC 位址，不帶帳號或登入資料。在本程式確認過的憑證，瀏覽器仍可能顯示警告。
   點選尚未登入的裝置會開啟登入畫面。登入成功或按 Back 後回到 Remote console。沒有裝置管理權限的帳號不能從這裡登入。
   已登入的裝置可按 Check support，以唯讀方式檢查 BMC 是否透過 Redfish 回報遠端主控台、序列主控台（SOL）、虛擬媒體與單次開機。顯示「未回報」時，BMC 網頁仍可能提供該功能。檢查不變更設定，結果不儲存。實機的虛擬媒體仍未開放。
   序列主控台一列顯示 BMC 回報的連線方式，例如 SSH 或 IPMI，另列出 BMC 已啟用的服務與埠號。只有服務開啟不代表能連到主機的序列主控台，主機的 BIOS 也需要開啟序列埠重新導向。本程式尚未提供 SOL 連線。
   同一頁可設定單次開機。選項限 BMC 有列出的 PXE、CD / DVD、USB、硬碟與 BIOS 設定，確認後才送出並讀回，結果記入稽核。設定只影響主機下一次開機，程式不會重新啟動主機。Clear boot once 可取消。BMC 已設定永久開機覆寫時不變更。需要設定權限。
3. Open in browser 開啟外部 HTML5 展示頁。模擬器只在回送介面提供此頁，鍵盤與滑鼠事件只在分頁內顯示，沒有遠端影像串流或主機控制。關閉 Demo 後請一併關閉分頁。
4. Mount rescue.iso 或 Mount boot.img → Submit change。模擬器只記錄唯讀範例映像的掛載狀態，不下載檔案。切換前先 Eject 並確認。Cancel 取消尚未送出的操作。
5. 在 Boot once 選 CD / DVD、USB 或 PXE，確認後回讀。此步驟不重啟主機。在模擬器的 Power 頁另行執行 GracefulRestart，再回 Remote 按 Reload，應顯示 Disabled。Audit 可查操作紀錄。
6. 若狀態改變或結果不明，先 Reload，確認後再操作。專項測試請先關閉 Demo，在 Windows 套件目錄執行 `python tests/test_remote.py remote_check.exe`。

目前僅支援實驗室模擬。廠商 KVM、實際媒體資料傳輸、Ubuntu、視窗互動與完整回歸驗收仍待完成。

## v0.7.1 本機密碼管理（Windows 驗收未完成）

- Password saved 顯示 Yes、No 或 Unavailable。切換 Profile 或帳號會清空密碼欄並關閉 Save password。
- 第一次或之後登入都可開啟 Save password 開關。密碼留空只讀取已存值。Update password 需輸入新密碼，確認共用清單後登入，驗證成功才儲存。此動作不修改 BMC 密碼。
- Forget password 會列出本機已知共用裝置。Cancel 保留原值，Confirm forget 只刪除該筆本機密碼，不移除裝置或撤銷現有 Session。
- Demo 重啟會更換密碼。測試跨程序登入時請保持模擬器執行，只以 `manager.exe --lab` 重開管理程式。
- 在具備 Windows 認證管理員存取權的測試使用者工作階段，設定下方建置 PATH 後執行 `python tests/test_vault.py build/vault_check.exe`。此獨立測試使用隨機 Profile，檢查跨程序讀寫、覆寫、隔離、刪除與測試 SQLite。它不啟動 BMC，完整驗收項目見 plan.md。


Windows x64 開發測試版，未經程式碼簽章。已實作的功能見下方各節，尚未實作的項目見 [plan.md](plan.md)。標示「僅限模擬器」的功能不能用於實機。

## Windows 展示

1. 解壓整個 Windows 套件，保留所有 DLL。確認 python --version 可執行，測試版本為 Python 3.12。
2. 雙擊 Demo.exe，啟動時不開啟命令提示字元視窗。Python 僅供模擬器和測試使用，不需額外 pip 套件。程式在暫存目錄建立兩天有效的測試憑證，不會變更系統信任庫。
3. 預期看到 10 台，8 台 SSDP + HTTPS，2 台 HTTPS only。All sources 切換來源，Discover 重新探索，Cancel 保留上次完整結果。每 300 秒自動更新。
4. 關閉視窗會結束模擬器。若視窗未開，確認本機 UDP 19190、TCP 18441–18450 未被占用，且未同時執行測試。

單開 manager.exe 會探索設定的預設範圍，未修改時為實體網段 10.1.9.0/24，啟動時及每 300 秒自動執行一次，請確認已獲授權。加上 `--lab` 才會改查上述本機測試端點，沒有模擬器及配對憑證時不會顯示節點。Demo.exe 會自動帶入 `--lab`。登入 Windows 時啟動僅能在 `--lab` 模式設定，啟動後也維持模擬模式。預設視窗為 1440 × 900，最小尺寸 1280 × 800。

## v0.7 韌體更新實驗版

韌體派送僅支援本機模擬器。沒有正式廠商映像或金鑰，實機模式只提供唯讀偵測，不能安裝韌體。Windows x64 已編譯，執行測試受到環境限制，尚未通過 Windows 驗收。

1. MinGW x64 可直接連結 Git for Windows 的 libcrypto-4-x64.dll，其他組態使用 OpenSSL 1.1.1 以上開發套件。Windows 使用與 UCRT64 工具鏈相容的版本，部署時須包含對應 DLL。維持 manager 與 Demo 的 Windows GUI 子系統。
2. 在 Demo 登入 Lab BMC 01 與 02，從 Power 依順序選取，或從側欄 Groups 選取群組。接著開啟側欄的 Firmware，選 BMC 或 BIOS，檢查型號、版本、發行說明、SHA-256 和目標。輸入 UPDATE 再按 Update in order。變更選取後須重新選擇套件。
3. 第 04 台使用不相容型號，第 03 台模擬派送失敗。重開 Demo 重置版本。Audit 顯示逐台操作與讀回結果。停止或失敗不會自動回滾已完成的裝置。
4. 測試命令為 ctest --test-dir build --output-on-failure。單獨執行 python tests/test_firmware.py build/firmware_check 可測試更新核心，Windows 加 .exe。測試與 Demo 不可同時占用相同回送連接埠。
5. 目前僅有當次 Demo 產生的測試庫及順序派送。持久化廠商套件、更新排程、有限並行、正式信任來源及實機更新尚未實作。
6. 唯讀偵測可用於實機與 Demo。開啟側欄的 Firmware，點選尚未登入的裝置會開啟登入畫面，登入後回到 Firmware，再按 Check support。Demo 需先按右上方的 Check support 切換。程式讀取 `/redfish/v1/UpdateService` 與 `FirmwareInventory`，顯示更新服務狀態、更新方式（`MultipartHttpPushUri`、`SimpleUpdate`、`HttpPushUri` 或廠商自訂）、檔案大小上限，以及各韌體的版本與是否可更新。不能更新時顯示原因。
   - 只送出讀取請求，不寫入 BMC，結果不儲存，需要時再按 Check again。需要 `f` 權限。
   - 「BMC 支援韌體更新」只代表 BMC 提供標準的更新方式，本程式目前仍不能對實機安裝韌體。
   - 最多讀取 64 項或 60 秒。單一項目讀取失敗時保留其餘內容，並標示清單不完整。
   - Demo 的 03 至 09 模擬停用、不可更新、未提供、僅廠商自訂、拒絕存取、僅 SimpleUpdate 與清單不完整。
7. 單台 BMC 更新目前只開放給 Demo。偵測結果的 BMC 列出現 Update 按鈕時，依序進行：
   - 選擇韌體檔案，貼上公布的 SHA-256（Ctrl+V），輸入版本說明中的新版本。雜湊不符、版本相同或較舊時不能開始。版本格式無法比較時會提醒自行確認。
   - 輸入大寫 UPDATE，按 Start update。程式重新核對裝置與目前版本，再以 `MultipartHttpPushUri` 邊讀邊傳，並顯示上傳與安裝進度。
   - BMC 重新啟動後登入失效，請從 Discovery 重新登入，程式會讀回版本，相符才記為 Verified。
   - 檔案只上傳一次。連線中斷時記為 Unknown，不會自動重送。上傳期間不能關閉程式，該台裝置的其他操作也會略過。
   - Demo 可用內容以 `LAB-BMC-2.2.0` 開頭的檔案測試，新版本輸入 2.2.0。雜湊可用 `Get-FileHash 檔案` 取得。

## v0.6 單台裝置設定

1. 執行 Demo.exe，從 Discovery 選取 Lab BMC 01，以 operator 及畫面下方的當次密碼登入。開啟側欄的 Configuration，在該台裝置按 Configure，也可從裝置詳情按 Configuration。僅已探索、納管且已登入的裝置可用。
2. BIOS 顯示版本、目前值與待生效值。BMC 列出的設定都會顯示，項目多時以捲軸瀏覽，密碼項目不顯示內容，修改方式見下方。只有 BMC 提供待生效資源（`Bios/Settings` 或 `Bios/SD`）、ETag 與選項說明時才能修改，且限標示為可修改的選項型、開關型、數字與文字項目，數字須有 BMC 提供的上下限，文字須有長度上限。值的格式和說明檔的類型不同時，例如選項型的值是數字，只開放能由選項或上下限確定合法值的項目，並照原本的格式送回。其餘顯示不能修改的原因。文字只能使用英文、數字與符號，最長 120 字，不能清空，BMC 有格式規則時一併檢查。程式不檢查設定之間的相依關係，設定錯誤可能讓主機無法開機。沒有說明資料時顯示 BMC 的內部名稱。讀取失敗或整頁唯讀時，原因會記入 Audit 的 BIOS / Read，包含 BMC 回覆的代碼。部分廠牌需要另購授權才能讀取。按 Edit，從下方的下拉選單挑選新值，數字與文字則直接輸入，再按 Next: review。核對帳號、UUID、端點、資源、原值與新值後輸入大寫 APPLY，按 Apply one change。程式讀回 Pending，不會重啟主機。模擬器不模擬 BIOS 實際開機套用。
   - 密碼項目：在該列按 Edit，輸入目前密碼與兩次新密碼。尚未設定密碼時，目前密碼留空。長度依 BMC 提供的範圍，只能使用英文、數字與符號，頭尾不能有空格，也不能用來清除密碼。
   - BMC 須提供 `Bios.ChangePassword` 動作並列出該項目，或標示該項目可修改且有長度上限，否則顯示不能修改的原因。採用後一種方式時沒有目前密碼欄位。
   - 密碼只送往該台 BMC，不寫入備份、稽核或匯出的 JSON，也不能由 JSON 匯入。BMC 不會回傳密碼，因此只能確認 BMC 已接受，請重新啟動主機後到 BIOS 設定畫面測試。忘記密碼時可能無法進入 BIOS 設定。
3. Export JSON 在儲存資料夾產生 bios-時間戳.json。以同台裝置匯出的檔案為範本，編輯 Attributes 並另存成 UTF-8 bios-import.json。Compare JSON 核對 UUID、欄位及列舉值，只列出與目前有效設定不同的項目。Pending 僅供參考。每次確認只套用一項，再次比較可核對剩餘差異。Reload 離開比較。
4. Network 顯示 MAC、主機名稱及受支援的靜態 IPv4，Ctrl+A 清空選取欄位。Demo 可在 127.0.0.1 和 127.0.0.2 間切換，兩個回送位址均使用 TCP 18441–18450。改 IP 後按 Discover，重新登入。實機限原網段及已指定的管理範圍，保留遮罩和閘道。程式僅能排除已知衝突，請預先確認新 IP 可用、憑證涵蓋新位址，並備妥現場救援管道。
5. Accounts 顯示本機帳號、角色、啟用與鎖定狀態。只有可確認目前操作者是已啟用且未鎖定的 Administrator，才允許啟停、新增或刪除其他帳號。目前操作者一律受保護，因此至少會保留一個可用的管理員。模擬器的帳號僅示範管理狀態，實際登入仍使用 operator。
   - 新增：按「新增帳號」，輸入使用者名稱、角色與兩次密碼。名稱限 1 至 16 個英文字母、數字、點、連字號或底線。密碼長度依 BMC 的 `AccountService`，未提供時為 8 至 20 字元。BMC 可能另有複雜度要求，例如混用大小寫字母、數字與符號。不符時顯示 BMC 回傳的代碼與被拒絕的欄位名稱，不顯示輸入的值。
   - 刪除：在該列按「刪除」，輸入帳號名稱確認。刪除後無法復原，使用該帳號的人員或工具會無法登入。
   - 送出後讀回帳號清單，確認後才顯示完成。沒有收到回應時不自動重送，請重新讀取再決定是否重試。
   - 帳號欄位數量固定、不接受 `POST` 或 `DELETE` 的 BMC，改用未使用的欄位新增，刪除時先停用再清除名稱。
   - 密碼只送往該台 BMC，不寫入備份、稽核或認證庫。
6. 寫入前將該頁支援的設定備份到 SQLite config_backup，Audit 記錄操作與結果。儲存的帳號及網路資料應限制存取，備份不包含密碼及工作階段權杖。未驗證不代表變更未生效，請先由管理介面確認，避免重送。
   Time 分頁顯示 BMC 時間及與這台電腦的落差，可設定下列項目，每次一項：
   - BMC time：按「同步」設成這台電腦的時間，送出時才取得目前時間。按「編輯」可自行輸入 `YYYY-MM-DD HH:MM:SS`，省略時區時使用 BMC 目前的時區。NTP 啟用時須先停用。讀回容許 5 秒誤差。
   - Time zone offset：UTC 偏移，例如 `+08:00`，輸入 `8` 會自動補齊。與這台電腦不同時，編輯欄預先填入這台電腦的時區。
   - Time zone name：時區名稱，例如 `Asia/Taipei`。BMC 有提供 `TimeZoneName` 才會列出。
   - NTP servers：1 至 8 個名稱或 IP，以逗號或空白分隔，送出後取代原有清單。編輯欄最多 120 字元。
   - NTP：啟用或停用。請先設定伺服器再啟用。

   改時區不會修正走錯的時鐘，時間不準請設定 NTP，沒有 NTP 伺服器時再手動設定。校時需等 BMC 連上伺服器，按 Reload 查看落差。已保存的事件不會改變。改動時鐘後 BMC 可能結束目前登入。部分 BMC 不接受寫入時間，會顯示 BMC 回傳的代碼。欄位取自 Manager 的 `DateTime`、`DateTimeLocalOffset`、`TimeZoneName` 與 NetworkProtocol 的 `NTP`，BMC 未提供的項目不會列出。
7. 本版採標準資源路徑及 JSON @odata.etag，帳號與時間另支援 ETag 回應標頭。未提供可用 ETag 的資源不允許修改。僅驗證 Windows 回送模擬器。尚未實作批次套用、完整 BIOS 相依規則、開機順序、恢復預設、DHCP、IPv6、DNS、VLAN、帳號解鎖、變更既有帳號的角色或密碼。

## v0.5 事件與通知

1. 在 Windows 解壓後啟動 Demo.exe。點 Lab BMC 01，使用 operator 及詳情頁下方的當次密碼登入。回清單點 Events。
2. 模擬器先以 SSE 送出風扇異常，第二次連線回覆 HTTP 503。程式改讀 Manager 日誌，合併同一事件並記錄後續異常與恢復。預期三筆風扇事件，第一次異常與恢復各觸發一次通知。可搜尋 Fan 排除其他感測器變化。
3. 搜尋支援裝置名稱、IP、UUID、訊息或來源資源。裝置、群組、嚴重度及事件時間以下拉選單篩選，選擇群組時包含子群組。清單依事件時間由新到舊排列，以本機時區顯示，裝置沒有提供時間或格式無法辨識時改用接收時間。裝置時鐘不準時，事件時間也會不準，可在全文畫面比對接收時間。清單每筆只顯示一行，過長的訊息以「…」結尾，點選該列可查看全文、事件時間與接收時間，按 Close 或 Esc 關閉。以右側捲軸或滑鼠滾輪瀏覽，右下角顯示目前範圍與總數。Ctrl+A 清空輸入欄。Mark all read 將符合目前篩選條件的警告與嚴重事件全部標為已讀。標為已讀只影響本機紀錄，不清除 BMC 的 SEL。Clear 經確認後清除這台電腦上符合目前篩選條件的事件，需要稽核權限（a），不會清除 BMC 的日誌。清除的內容不再顯示或匯出，但會留在資料庫直到保存期滿，避免 BMC 的舊日誌在下次登入時重新匯入。CSV 與 JSON 匯出全部符合條件的事件到儲存資料夾。notify 表示符合通知條件，不代表已送達。
4. Windows 預設開啟系統匣通知，音效預設關閉，Events 頁的 Desktop 與 Sound 按鈕只影響本次執行，每次啟動的預設值在 Settings 的通知頁調整。Windows 的專注輔助開啟時，通知只收進通知中心，不會跳出，Events 頁會顯示提示。Desktop off 不會停用已設定的外部通知。
5. 外部通知預設關閉，Demo 不對外傳送。實機模式啟動前設定 BMC_NOTIFY=1，再指定 BMC_WEBHOOK 為 HTTPS URL 或 BMC_SMTP 為 smtps://主機:465。接收端的憑證須受 Windows 信任，且名稱與網址相符。使用內部 CA 時，請先將 CA 憑證加入 Windows 的受信任根憑證。郵件需設定 BMC_MAIL_FROM 和 BMC_MAIL_TO 各一個地址，驗證時同時設定 BMC_MAIL_USER 及 BMC_MAIL_PASSWORD。使用受保護的程序環境，勿將秘密寫進版本庫或指令稿。傳送內容含裝置端點、嚴重度與事件訊息，請僅設定獲授權的接收端。未提供 STARTTLS、持久佇列或自動重送。
6. 未公告 SSE 或串流失敗時以約 30 秒間隔輪詢。支援第一個 Manager 下最多四個 LogServices 的內嵌紀錄，逐頁讀取。首次讀取時分批補齊舊紀錄，之後只讀第一頁與最後一頁，每批最多 512 筆。超過 5 分鐘或時間無法辨識的補收日誌只保存，不推播。廠商自訂欄位、遠端清除與實體 BMC 仍待驗證。
7. 自動測試另用本機 TCP 18451 模擬加密郵件接收。驗證 SSE 中斷、重複抑制、恢復、確認、匯出、保存期限及本機 Webhook 與郵件接收。桌面通知及提示音仍需互動驗證。

## v0.4 群組、電源與排程

1. 在 Demo.exe 內分別登入 Lab BMC 01 與 02。帳號為 operator，當次密碼顯示於詳情頁下方。回到清單，從側欄開啟 Power control。
2. 依序按裝置旁的 +，數字代表執行順序。新增群組時開啟側欄 Groups，用 + 選取裝置（不需登入，點選尚未登入的裝置其他位置會開啟登入畫面，登入後回到原頁），輸入路徑（例如 Lab/Rack1）及選填的標籤（例如 west,test），按 Add to group。群組隨第一台裝置建立，標籤留空會清除裝置原有的標籤。Remove from group 將選取的裝置移出群組並保留標籤。Existing groups 列出既有群組與裝置數（含子群組），點選後填入路徑。Select matching 會依端點排序，空白群組代表全部，父路徑包含子群組。可用單一標籤縮小範圍。Rename 改名整個子樹，Detach group 只解除群組關係。
3. 選取裝置時會讀取 BMC 公告的電源動作，只啟用支援的按鈕。選取多台時只啟用共有的動作，沒有選取裝置時全部停用。BMC Reset 使用 GracefulRestart，BMC 只提供 ForceRestart 時改用強制重新啟動，檢閱時會提醒。讀到的可用動作會記入 Audit 的 Power / Read。讀取失敗時保留先前讀到的清單，每隔幾秒重試，最多讀 6 次。從未讀到時停用按鈕，清除選取後重新選取可再讀一次。Lab BMC 02 不支援 ForceOff，以下步驟先取消選取它。在本機模擬器選 ForceOff、Now，設定間隔 0 至 3600 秒。按 Next: review，逐頁確認帳號、目標與順序後輸入大寫 YES，再按 Confirm and run。只選擇動作不會送出指令。送出後 2 分鐘內感測器讀取逾時只略過並記入 Audit，不結束登入，HTTP 401 和 403 不適用。平常連續三輪逾時才結束。清單的主機電源欄顯示最近一次讀到的狀態，未登入時顯示「-」。開機或關機較慢時先顯示 Accepted: not verified，之後開機、關機最多持續確認 3 分鐘，重新啟動最多 5 分鐘，確認後補記 Verified。主機已關機時，只有 On 會執行，其他電源動作會略過。Audit 預期 01 顯示 Verified，02 顯示 Skipped: unsupported 與該 BMC 可用的動作。BMC 沒有列出可用動作時顯示 reset options not listed，拒絕時顯示 HTTP 代碼與 Redfish 訊息代碼。Stop pending 取消尚未派送的操作，已送出的指令無法撤銷。實機操作可能中斷服務或遺失資料。
4. Once、Daily、Weekly 使用本機時間 YYYY-MM-DD HH:MM:SS，週期從首次日期起算。點欄位後用 Ctrl+A 清空重填。排程固定當次清單，後續群組變更不影響目標。側欄 Schedules 列出排程，按 New schedule 新增，也可暫停，再編輯並重新確認，或刪除。單次執行完保留停用紀錄。
5. 關閉程式停止排程，重開需登入並重新確認。逾時超過 30 秒不補跑。無有效工作階段、身分不符、未發現、不支援或無法確認唯一資源時略過。重啟依 LastResetTime 核對，NMI 只記錄接受。未驗證或結果不明時請先獨立檢查設備，不要直接重送。
6. Windows 套件內的 power.png 是操作畫面。群組採路徑輸入，尚未支援拖放、群組匯入匯出及上層認證繼承。僅在本機模擬器驗證。

## v0.3 監控與歷史

1. 解壓後啟動 Demo.exe，選擇 Lab BMC 01，輸入詳情下方當次隨機產生的模擬密碼，按 Sign in & manage。測試時不必開啟 Save password。
2. 按 Sensors。左側為最近一輪讀值，右側曲線與統計依查詢時段更新。模擬器提供 CPU、GPU、VRM、DIMM 溫度、12V 電壓、CPU 風扇及系統功耗。CPU 模擬器每 16 筆循環，依序測試正常、警告、嚴重、警告、恢復。
3. 點選感測器更換曲線，Compare 疊加另一個同單位感測器。取樣間隔從下拉選單選擇 1、5、10 或 30 秒，適用於所有使用中的裝置。此選擇只影響本次執行，重啟後回到 Settings 的取樣間隔（預設 5 秒）。最多四台並行輪詢。返回清單仍會監控，左側顯示使用中裝置、告警感測器及停止取樣數。
4. 時間範圍從下拉選單選擇最近 5 分鐘、1 小時或 24 小時。Older、Newer 前後翻頁，Latest 回到當前。點 Export CSV 將所選感測器該時段的資料寫入儲存資料夾。CSV 時間為 Unix 毫秒，數值顯示至小數點後兩位，圖表用本地時間。圖形最多 320 個時間格，長時段可能略去短暫尖峰，統計採完整有效讀值。
5. 以 + / - 調整本機 Warning、Critical，按住可連續調整。電壓每次 0.01 V，風扇 50 RPM，其他單位為 1。Reset limits 在下一輪恢復硬體公告門檻。設定依裝置 UUID 及感測器路徑保存，不會修改硬體。BMC 同時公告上下限時，兩側都會判斷，並可分別調整。只有一側時只調整該側。沒有讀值顯示 Unknown。
   未安裝、已停用的感測器與狀態代碼另外標示，不影響整體健康，也不發出告警。狀態代碼以十六進位顯示，不畫趨勢。機殼入侵等只有狀態、沒有讀值的感測器同樣視為狀態代碼，但 BMC 回報 Warning 或 Critical 時會照常影響健康並告警。清單預設不列出未安裝與已停用的感測器，按「顯示未安裝／停用」可展開。超過 8 項時，拖曳清單右側捲軸或用滑鼠滾輪捲動。頁面下方顯示最後取樣時間，讀值沒有變化時，可由此確認仍在更新。
6. 關閉 Live 開關會停止該裝置後續輪詢並釋放工作階段。重新開啟 Live 會回到登入畫面，驗證成功後自動回到 Sensors。連線失敗會停止取樣，需手動重新登入。BMC 以 401 或 403 拒絕讀取時，程式會先查詢目前的登入是否仍有效，這一步不重送密碼。查詢回 401 表示登入已失效，若登入時選擇儲存密碼或使用已儲存的密碼，程式會核對裝置身分與憑證後自動重新登入，並記入 Audit。登入被拒或未儲存密碼則停止，密碼被拒後不會再試。查詢也回 403 時，會再等待並重查，合計約 30 秒。仍有效就略過這一輪並繼續，連續三輪被拒或登入未恢復則停止。帳號密碼錯誤、BMC 拒絕登入，以及登入成功後又被拒絕，會顯示不同訊息。停止、略過與手動關閉 Live 都會記入 Audit 的 Sensor sampling，包含錯誤碼、路徑、已完成的輪數與時間。登入期間主機電源狀態改變時，Audit 會另記一筆 Host power，例如 On > Off，不論由本程式或其他方式開關機。帳號欄是程式目前登入的帳號，不代表由該帳號操作。兩次讀取之間就完成的重新啟動不會記錄。點選 Audit 的結果可在頁面下方查看全文。重新啟動仍可從 Managed 讀取歷史。取樣期間定期清除超過保存天數的讀值及狀態變化（預設 30 天，可在 Settings 改為 60 或 90 天），移除裝置不立即刪除歷史。

此版支援 Chassis 指向的 Sensors 集合，包括內嵌讀值與個別成員連結。Chassis 與 Sensors 集合會逐頁讀取，最多 32 頁，且只接受同一集合的下一頁連結。清單讀不完整時，畫面會提示，整體健康不會顯示為 Normal。目前未支援舊式 Thermal / Power 資源或 OEM 專用格式。告警顯示於軟體內並記錄到 SQLite，外部通知設定見 v0.5。

## 裝置納管

1. 點選清單中的裝置，開啟 Controller overview。模擬器帳號為 operator，測試密碼由展示啟動器每次隨機產生，顯示於詳情頁下方。重新啟動後請使用新的密碼。僅適用於本機模擬器。
2. 填入 Profile name、Username、Password，按 Sign in & manage。程式先驗證憑證和裝置 UUID，再建立 Session、讀取第一個 Manager 的型號、韌體、健康狀態及 BMC MAC 位址，以及主機的製造商、型號、UUID 與 BIOS 版本，儲存本機紀錄，若有 Chassis 連結則保留記憶體中的 Session 供取樣使用。驗證失敗不自動重試。
3. Save password 預設關閉。開啟時將成功驗證的密碼寫入 Windows Credential Manager 或 Linux Secret Service，覆寫同名設定檔與帳號的既有密碼。Choose profile 選單列出已納管紀錄中的設定檔和帳號。密碼留空可取用已保存的密碼，只在信任的裝置上使用。未提供獨立的設定檔編輯或刪除頁。
4. Controller overview 上方以三張狀態卡顯示健康狀態、主機電源與指示燈，登入期間隨取樣更新，停止取樣後電源與指示燈以灰色顯示最後已知狀態。下方分為 BMC（類型、名稱、型號、韌體、UUID、MAC）與主機系統（製造商、型號、BIOS 版本、UUID）。「-」表示裝置未提供，提示重新登入則表示該欄尚未讀取，常見於舊版納管的裝置。BMC MAC 取自 Manager 的 `EthernetInterfaces/eth0`，沒有 eth0 時改用目前連線 IP 所在的介面。
5. 從側欄開啟 Devices。重新啟動後仍可查閱上次成功讀取的控制器資訊與歷史取樣，重新登入才會繼續取樣。已納管裝置不在探索結果中也能登入，例如掃描尚未完成或 BMC 當下沒有回應。送出密碼前會核對憑證與 UUID，不符時顯示原因。掃描發現相同端點換了裝置、UUID 出現在其他端點或憑證未確認時，須重新探索或確認憑證。
6. 登入後在裝置畫面按 Locator LED，可將主機的識別指示燈設為 Lit（亮起）、Blinking（閃爍）或 Off（關閉），以便在機櫃中找到裝置。按下選項就會立即送出，Cancel 不送出。需要電源權限。程式先寫主機資源（Systems），讀回未改變時再改寫同一台主機的機箱（Chassis），各送一次並讀回確認。結果與 BMC 回應的錯誤碼顯示在頁面下方並記入稽核。側欄的 Locator LED（指示定位燈）列出所有裝置目前的燈號，已登入的裝置可在清單上直接切換，不必逐台開啟。
7. 在詳情連按兩次 Remove from list 會移除本機紀錄，並取消該位址的憑證指紋確認，下次登入前須重新確認。取消確認限管理員，其他帳號移除裝置時會保留。BMC 不受影響。共用密碼可用 Forget password 另行刪除。

### Profile（設定檔名稱）

Profile 是自訂的登入標籤，用來區分和找回存在本機的密碼。它不是 BMC 上的設定，也不會傳給 BMC，實際登入使用 Username 和密碼。Profile 與 Username 合起來對應一筆已儲存的密碼，兩者都必須填寫。

| 情況 | 建議填法 |
| --- | --- |
| 多台 BMC 的帳號和密碼都相同 | 使用同一個 Profile，密碼只需儲存一次 |
| 帳號相同但密碼不同 | 使用不同的 Profile，例如 `RackA`、`RackB`，避免互相覆寫 |

1. 第一次登入：自訂 Profile name，填入 BMC 的 Username 和 Password。需要保存密碼時開啟 Save password，按 Sign in & manage，再按 Verify and save。登入成功後才會儲存。
2. 再次登入：已納管的裝置會帶入上次的 Profile 和 Username。顯示 Password saved. Leave blank to use it. 時，密碼留空即可登入。
3. 在其他裝置沿用：從 Choose profile 選單挑選已納管裝置用過的 Profile 和 Username。選擇後會清空密碼欄，不會自動登入。
4. BMC 密碼變更後：輸入新密碼，按 Update password，確認後以新密碼登入，成功才取代原有的儲存值。這不會變更 BMC 上的密碼，共用同一組 Profile 和 Username 的裝置都會改用新值。
5. 刪除已儲存的密碼：按 Forget password，核對共用裝置清單後按 Confirm forget。裝置紀錄和 BMC 帳號不受影響，共用的裝置下次登入都要重新輸入密碼。

裝置紀錄只保存 Profile 和 Username，密碼存放在 Windows Credential Manager。模擬模式與實機的密碼分開儲存，相同的 Profile 名稱不會互相影響。儲存、更新、刪除或使用已存密碼需要認證管理權限，沒有權限的帳號只能每次手動輸入密碼。改用另一個 Profile 登入成功後，該裝置會改記新的 Profile，原有的已存密碼仍會保留。

在 Windows Credential Manager 中，實機密碼的名稱為 `LvglBmcManager/Devices/<Profile>/<Username>`，模擬模式為 `LvglBmcManager/Lab/<Profile>/<Username>`。

#### 刪除 Profile

程式沒有單獨刪除 Profile 的按鈕。Profile 只是已存密碼與裝置紀錄中的名稱，依下列順序清除：

1. 在裝置詳情填入要刪除的 Profile 和 Username，按 Forget password，核對共用裝置清單後按 Confirm forget，刪除已儲存的密碼。
2. 將使用它的每台裝置改用其他 Profile 重新登入，或連按兩次 Remove from list 移除裝置。沒有裝置使用後，Choose profile 就不再出現該名稱。

移除裝置需要全域的裝置管理權限，並會一併刪除該裝置的自訂名稱、群組和機櫃位置。若已先改用其他 Profile，舊密碼仍留在本機，可在任一裝置詳情手動填回舊的 Profile 和 Username，再按 Forget password 刪除。

Windows 預設資料夾為 %APPDATA%/LVGL/BMCManager，亦可將 BMC_DATA_DIR 指向既有且僅限本人存取的資料夾。lab.sqlite 與 devices.sqlite 分開保存模擬及實機清單。SQLite 含端點、UUID、MAC 位址、顯示名稱、設定檔、帳號、主機製造商、型號、韌體、BIOS 版本與健康狀態，不含密碼或 Token。設定檔名稱與帳號限英文、數字、空格和 _-.@，最多 48 字元。自訂裝置名稱、Devices 搜尋與 Events 搜尋可用中文等輸入法，其他欄位以英文和 ASCII 輸入為主。

## 管理網段

未指定 --scope 時使用設定 > 探索的預設掃描範圍，內建值為 10.1.9.0/24。預設範圍依使用者分別保存，儲存後立即用於後續探索，下次啟動及 --scan 也會使用。僅對已獲授權的 IPv4 網段使用 --scope，接受單一 /24 至 /32。Discovery 頁右上的掃描範圍也可直接輸入單一位址或同樣大小的網段，並自動整理為標準 CIDR（192.0.2.77/24 會改成 192.0.2.0/24）。Ctrl+A 清空，Esc 還原，按 Enter 或 Discover 才套用。範圍只在本次執行有效，每 300 秒的自動探索會沿用。新掃描完成後，不在結果內的裝置無法登入或執行電源作業，到期的電源排程也會略過，改回原範圍重新掃描即可恢復。模擬模式及群組受限的帳號不能變更。改寫 BMC 位址時仍只允許啟動時指定的範圍。側欄下方顯示這台電腦的目前時間與日期，沿用設定的 12 或 24 小時制，時區以作業系統為準。其下的「本機 IP」顯示這台電腦連往掃描範圍時使用的 IPv4 位址，約每 5 秒更新，沒有可用的網路時顯示「-」，模擬模式顯示 127.0.0.1。程式由通往掃描範圍的網路介面送出一次 SSDP 查詢（多播 TTL 為 2），並檢查範圍內每個位址的 HTTPS 443，同時最多 32 個。SSDP 回應以標準的 `AL` 或部分裝置使用的 `LOCATION` 辨識，只用於標示來源及優先檢查，沒有回應的裝置仍會由 HTTPS 找到。BMC 若在服務根的 HTTPS 回應標頭提供 `X-MANUFACTURER` 或 `X-MODEL`，開啟設定 > 探索的「顯示製造商 / 型號」後，清單會顯示製造商與型號，未提供顯示「-」。憑證尚未確認或已變更的裝置同樣會顯示。此選項預設關閉。來源欄與來源篩選也包含這些裝置，確認或取消確認憑證後保留最近一次掃描的 SSDP 結果。這兩個是廠商自訂欄位，只供辨識，不用於核對身分。自動探索僅取服務根，只有手動按下登入才建立工作階段。以 --scan 取得文字結果。請勿將測試憑證用於正式環境。

BMC 以憑證指紋確認身分。Windows 版隨附的 libcurl 不含公用 CA 清單，也不讀取 Windows 憑證存放區，因此第一次連線的 BMC 都需要確認。舊版的 BMC_CA_FILE 與 BMC_TLS_NAMES 環境變數已移除，設定後不會生效。憑證未通過驗證的位址會列在 Discovery，狀態為 Confirm certificate。點選後顯示憑證的 SHA-256 指紋、主體、簽發者與有效期間，請與 BMC 本機畫面或其他可信來源比對，相符再按 Fingerprint matches。只有管理員可以確認。確認前只讀取憑證與服務根，以顯示製造商與型號，不送出帳號與密碼。此時對方身分尚未確認，製造商與型號不能當作核對依據。

確認結果依位址記在資料目錄的 bmc-trust.txt，此後該位址只接受同一把公鑰，不再檢查憑證鏈、名稱與有效期限。公鑰不同時拒絕連線，Discovery 顯示 Certificate changed，並列出新舊指紋，須重新確認才能使用。以同一把公鑰重新簽發的憑證仍會接受。若多台設備共用原廠預設憑證，指紋無法分辨是哪一台，建議先更換為各自的憑證。要取消確認，開啟該裝置的詳情頁，按 Remove certificate trust 並再次確認。程式會刪除該位址的紀錄與裝置的自訂名稱、結束該裝置目前的登入、寫入稽核、回到前一頁，並重新檢查該位址，下次登入前須重新確認。管理員以 Remove from list 移除裝置時也會一併取消。只有管理員可以操作，按鈕只在該位址以指紋確認過時顯示。已不在清單內的位址，可在關閉程式後刪除檔案中的那一行。此檔案不含密碼，也不包含在資料庫備份內。裝置登入畫面的「檢視憑證」會重新讀取裝置目前的憑證，顯示指紋、主體、簽發者與有效期間，並說明是否和已確認的相符。檢視時不送出帳號、密碼，也不變更確認結果。

探索清單是候選服務。需有 RedfishVersion、Managers 及有效 UUID，缺少欄位、TLS 失敗及無回應均列入 Unverified。重複 UUID 保留首筆並計入 conflicts。其他連接埠、多網卡選擇、多網段同時探索、多控制器切換及自動背景登入尚未完成。取消時等待目前請求返回，單次上限為 Settings 的探索逾時，預設 2.5 秒，可改為 5 或 10 秒。實體網路、跨 VLAN 及多廠牌尚待驗證。

## 從 GitHub 取得原始碼

GitHub 版本不含執行檔。建置前請先取得固定版本的第三方原始碼。

~~~sh
git clone https://github.com/marktsai0316/lvgl-bmc-manager.git
cd lvgl-bmc-manager
git clone https://github.com/lvgl/lvgl.git third_party/lvgl
git -C third_party/lvgl checkout 80ca777e37a2b176770726a02e07a6fb79ef0b39
git clone https://github.com/DaveGamble/cJSON.git third_party/cJSON
git -C third_party/cJSON checkout 6d9f2443ab071f86e5d9b43025a40929ec41c46c
~~~

## 建置

本次開發版原始碼壓縮檔不含第三方相依套件。請依上方步驟取得 LVGL 9.6.0 與 cJSON 原始碼，版本依序為 80ca777e37a2b176770726a02e07a6fb79ef0b39、6d9f2443ab071f86e5d9b43025a40929ec41c46c。此版使用 cJSON 與 Python 標準庫取代原規劃的 nlohmann/json 與 FastAPI。使用 C++17、LVGL SDL2 後端及 libcurl，Windows 發行測試包使用 OpenSSL 版 DLL。

Windows 須有 CMake、Ninja、Python、C:\msys64\ucrt64 的 GCC 與 SDL2、Git for Windows 的 ucrt64 版 OpenSSL 及 libcurl。PowerShell 在原始碼目錄執行：

~~~powershell
.\build.ps1
$env:Path="C:\msys64\ucrt64\bin;C:\Program Files\Git\ucrt64\bin;$env:Path"
python simulator/demo.py build/manager.exe
~~~

Ubuntu 預備指令（未實測），需 GCC、CMake 3.22+、Ninja、libsdl2-dev、libsqlite3-dev、libsecret-1-dev、libcurl4-openssl-dev、Python 3 及 openssl。使用系統 libcurl 開發標頭，需 7.73 以上。

~~~bash
cmake -S . -B build -G Ninja -DLVGL_DIR="$PWD/third_party/lvgl" -DCJSON_DIR="$PWD/third_party/cJSON" -DCONFIG_LV_BUILD_DEMOS=OFF -DCONFIG_LV_BUILD_EXAMPLES=OFF -DCONFIG_LV_USE_THORVG=OFF -DCONFIG_LV_USE_THORVG_INTERNAL=OFF
cmake --build build -j 4
ctest --test-dir build --output-on-failure
python3 simulator/demo.py build/manager
~~~

## 驗證

在 Windows 套件目錄執行 python tests/test.py manager.exe。測試使用 SDL dummy 視訊及軟體渲染，會啟動本機 HTTPS 模擬器，以單播 UDP 測試 SSDP 訊息。檢查範圍限制、取消、重掃穩定性、十台清單、來源篩選、取消保留、移除信任憑證及重複 UUID。測試不涵蓋實際滑鼠、硬體加速或 LAN multicast。


整合測試使用加速時間取樣，兩輪各 16 次、每次 7 個感測器，驗證 224 筆資料、告警轉換、統計、CSV、過期清理及時段邊界。感測器測試另以本機模擬資料檢查分頁、不完整清單、上下限、未安裝、停用、狀態代碼及升級後的歷史紀錄。另檢查錯誤密碼無重試、登入與登出計數、SQLite 欄位與內容、重新啟動後還原、不重複新增及移除。模擬鍵盤測試直接呼叫事件處理函式。尚未驗證實體鍵盤、OS 密鑰庫讀寫、Ubuntu 或實機。Windows 版使用內建 WinSQLite3。
