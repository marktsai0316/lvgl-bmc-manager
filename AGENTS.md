# LVGL BMC Manager 開發指南

本指南適用於整個儲存庫。以繁體中文回報進度、驗證結果及尚未完成的項目。保留程式識別字與命令原文。

## 開始工作

1. 在專案根目錄執行 `git status -sb`、`git log -1 --oneline` 和 `git diff --stat`，區分既有修改與本次工作。保留使用者的未追蹤檔案，例如個人啟動腳本 `Demo.cmd`。
2. 依任務閱讀 `plan.md`、`docs/architecture.md`、`README.md` 和相關測試。區分規劃、模擬功能與已支援的實機功能。
3. 先確認功能是否已完成。若文件與程式不一致，記錄差異並依實際行為驗證。避免順帶改版號、重排無關程式碼或重寫歷史。

## 程式結構

| 工作範圍 | 優先查看 |
| --- | --- |
| 主迴圈、共用元件與對話框 | `src/main.cpp`、`src/widgets.inc` |
| Dashboard、裝置查詢與歷史資料 | `src/overview.inc`、`src/query112.inc`、`src/storage.cpp` |
| 機櫃位置與健康狀態 | `src/rack.h`、`src/rack.inc`、`src/storage.cpp` |
| 探索、工作階段與權限 | `src/discovery.cpp`、`src/session.cpp`、`src/access.cpp` |
| 登入、感測器與事件 | `src/detail.inc`、`src/monitor.inc`、`src/event_ui.inc`、`src/batch_login.inc` |
| 單機管理與返回流程 | `src/solo_ui.inc`、`src/detail.inc` |
| 電源、設定、韌體與遠端介面 | `src/power_ui.inc`、`src/config_ui.inc`、`src/firmware_ui.inc`、`src/remote_ui.inc` |
| 硬體清單與指示燈 | `src/hardware_ui.inc`、`src/led_page.inc` |
| 偏好設定、About 與翻譯 | `src/settings.inc`、`src/about.inc`、`src/language.h`、`resources/languages/` |
| 模擬環境與回歸測試 | `simulator/`、`tests/`、`CMakeLists.txt` |

## Windows 建置

使用 PowerShell、CMake 3.22 以上、Ninja、MSYS2 UCRT64、C++17、SDL2、Python 3 和 Git for Windows。建置腳本使用 Git 隨附的 libcurl，請核對安裝位置。以下命令從專案根目錄執行。

若原始碼套件已有 `third_party/lvgl/CMakeLists.txt` 和 `third_party/cJSON/cJSON.c`，執行 `.\build.ps1` 即可配置、編譯 Release 並執行 CTest。若 Git 工作目錄缺少相依原始碼，改用現有的外部目錄。以下為本機常用配置。

```powershell
$deps = Join-Path $HOME 'freertos-project\third_party'
$lvgl = Join-Path $deps 'lvgl'
$cjson = Join-Path $deps 'cJSON'
if (!(Test-Path "$lvgl\CMakeLists.txt") -or !(Test-Path "$cjson\cJSON.c")) {
    throw '請將 $deps 指向含有 lvgl 和 cJSON 的目錄'
}
.\build.ps1 -Lvgl $lvgl -Cjson $cjson
```

既有建置目錄可用下列命令增量編譯及測試。語系檔單獨修改時，主程式可能不會重新連結，請同步資源後再驗證。

```powershell
$env:Path = "C:\msys64\ucrt64\bin;$env:Path;C:\Program Files\Git\ucrt64\bin"
cmake --build build -j 8
if ($LASTEXITCODE) { throw '編譯失敗' }
cmake -E copy_directory resources/languages build/resources/languages
if ($LASTEXITCODE) { throw '語系同步失敗' }
ctest --test-dir build --output-on-failure
```

## 行為與安全界線

- Windows 的 `manager.exe` 和 `Demo.exe` 保持 GUI 模式。從檔案總管啟動、執行背景作業和離開時均不得閃出 CMD 視窗。保留可見的錯誤提示。
- 使用 LVGL 共用樣式。變更對話框後，測試實體鍵盤輸入、焦點切換、取消與確認。切換開關時同步更新文字。區分是否儲存本次密碼與是否已有憑證。
- 維護 en-US、zh-TW、zh-CN、ja-JP、ko-KR、fr-FR 六套 UTF-8 JSON。保留內部鍵名，例如 `System` 對應繁中「自動偵測」。驗證語言切換、重新啟動、缺字和文字截斷。
- Dashboard、歷史查詢及批次操作遵守使用者權限和群組範圍。BMC 在線與主機電源狀態分開呈現。趨勢圖沒有樣本時保留缺口。
- 預設只使用本機模擬器與測試資料。未經明確授權，不掃描實體網段、不對實機執行電源控制、BIOS 寫入或韌體更新。
- 保留 TLS 驗證、授權檢查與稽核紀錄。使用既有系統憑證儲存機制。禁止將真實密碼、權杖、私鑰或個人資料寫入原始碼、日誌、截圖及套件。

## 驗證與交付

- UI 快速檢查可執行 `ctest --test-dir build -R '^ui_languages$' --output-on-failure`。預覽使用 `.\build\ui_check.exe --preview`。自動測試通過不代表已人工驗證鍵盤、視窗或 Windows Credential Manager。
- 回歸測試涵蓋登入、整合、權限、離線儀表板、裝置載入、探索、憑證確認、感測器、遠端、韌體、SBOM 及語系。失敗時查看 `build/Testing/Temporary/LastTest.log`。檢查電源稽核結果是否附帶操作者識別碼，分別核對動作結果與身分，勿刪除稽核欄位來讓測試通過。
- 韌體變更在模擬器驗證型號、雜湊、簽章、錯誤型號拒絕、首台失敗停止派送，以及更新後版本重讀。
- 打包時分開產生原始碼與 Windows ZIP，保留舊版。核對相依原始碼、執行檔、DLL、授權文件、六套語系與適用手冊。排除本機資料庫、憑證、暫存檔與個人腳本。解壓至新目錄驗證，避免誤用開發環境的資源。
- 依使用者要求提交或推送。先執行 `git diff --check`，逐檔加入並檢查 `git diff --cached`。推送前核對 `origin` 指向 `marktsai0316/lvgl-bmc-manager`，抓取並比較遠端 `main`。保留遠端歷史，不強制推送。
- 推送後重新抓取遠端，核對提交與檔案內容。回報實際測試結果、套件路徑及已驗證的提交連結。若認證失敗，清楚區分本機提交與遠端狀態，勿要求使用者貼出密碼或權杖。
