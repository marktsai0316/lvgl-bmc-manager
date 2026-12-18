# lvgl-bmc-manager 0.2.0

Windows x64 開發測試版。提供 Redfish 探索、工作階段驗證、裝置詳情及本機清單。規劃文件中的後續版本功能尚未實作。未經程式碼簽章。

## Windows 展示

1. 解壓整個 Windows 套件，保留所有 DLL。確認 python --version 可執行，測試版本為 Python 3.12。
2. 雙擊 Demo.exe，啟動時不開啟命令提示字元視窗。Python 僅供模擬器和測試使用，不需額外 pip 套件。程式在暫存目錄建立兩天有效的測試憑證，不會變更系統信任庫。
3. 預期看到 10 台，8 台 SSDP + HTTPS，2 台 HTTPS only。All sources 切換來源，Discover 重新探索，Cancel 保留上次完整結果。每頁 10 台，每 300 秒自動更新。
4. 關閉視窗會結束模擬器。若視窗未開，確認本機 UDP 19190、TCP 18441–18450 未被占用，且未同時執行測試。

單開 manager.exe 預設只查詢上述本機測試端點，沒有模擬器及配對憑證時不會顯示節點。視窗設計尺寸為 1280 × 800，尚未完成自適應版面。

## v0.2 納管操作

1. 點選清單中的裝置，開啟 Controller overview。模擬器帳號為 operator，測試密碼由展示啟動器每次隨機產生，顯示於詳情頁下方。重新啟動後請使用新的密碼。僅適用於本機模擬器。
2. 填入 Profile name、Username、Password，按 Sign in & manage。程式先驗證憑證和裝置 UUID，再建立 Session、讀取第一個 Manager 的型號、韌體及健康狀態，登出後才儲存本機紀錄。驗證失敗不自動重試。
3. Save password 預設關閉。開啟時將成功驗證的密碼寫入 Windows Credential Manager 或 Linux Secret Service，覆寫同名設定檔與帳號的既有密碼。Next profile 循環選擇已納管紀錄中的設定檔和帳號。密碼留空可取用已保存的密碼，只在信任的裝置上使用。未提供獨立的設定檔編輯或刪除頁。
4. 返回 Device list，點左側 Managed。重新啟動後仍可查閱上次成功讀取的結果，並非即時監控。重新驗證須在當前探索結果中找到相同端點及 UUID。
5. 在詳情連按兩次 Remove from list 只移除本機紀錄。共用密碼需另由作業系統的認證管理工具移除。

Windows 預設資料夾為 %APPDATA%/LVGL/BMCManager，亦可將 BMC_DATA_DIR 指向既有且僅限本人存取的資料夾。lab.sqlite 與 devices.sqlite 分開保存模擬及實機清單。SQLite 含端點、UUID、顯示名稱、設定檔、帳號、型號、韌體與健康狀態，不含密碼或 Token。設定檔名稱與帳號限英文、數字、空格和 _-.@，最多 48 字元。使用者介面目前以英文和 ASCII 輸入為主。

## 管理網段

僅對已獲授權的 IPv4 網段使用 --scope，接受單一 /24 至 /32，透過預設介面送出 SSDP 並逐一檢查範圍內的 HTTPS 443。自動探索僅取服務根，只有手動按下登入才建立工作階段。以 --scan 取得文字結果。內部 CA 可透過 BMC_CA_FILE 環境變數指定受信任的 PEM 檔案。憑證需符合目標 IP。請勿將測試憑證用於正式環境。

探索清單是候選服務。需有 RedfishVersion、Managers 及有效 UUID，缺少欄位、TLS 失敗及無回應均列入 Unverified。重複 UUID 保留首筆並計入 conflicts。其他連接埠、多網卡選擇、多網段同時探索、多控制器切換及自動背景登入尚未完成。取消時等待目前請求返回，單次上限 2.5 秒。實體網路、跨 VLAN 及多廠牌尚待驗證。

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

原始碼壓縮檔含建置所需的 LVGL 9.6.0 與 cJSON 原始碼，版本依序為 80ca777e37a2b176770726a02e07a6fb79ef0b39、6d9f2443ab071f86e5d9b43025a40929ec41c46c。此版使用 cJSON 與 Python 標準庫取代原規劃的 nlohmann/json 與 FastAPI。使用 C++17、LVGL SDL2 後端及 libcurl，Windows 發行測試包使用 OpenSSL 版 DLL。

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


整合測試另檢查錯誤密碼無重試、登入與登出計數、SQLite 欄位與內容、重新啟動後還原、不重複新增及移除。模擬鍵盤測試直接呼叫事件處理函式。尚未驗證實體鍵盤、OS 密鑰庫讀寫、Ubuntu 或實機。Windows 版使用內建 WinSQLite3。

