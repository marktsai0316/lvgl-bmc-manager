#pragma once
#include <string>
// 以 Windows 預設程式開啟檔案、資料夾或網址。可能等待數秒，須在背景執行緒呼叫。
// 本機檔案要給路徑。file:// 網址會讓 Windows 長時間不返回。
#ifdef _WIN32
bool openExternal(const std::string& target);
#endif
