#include <windows.h>
#include <taskschd.h>
#include <comdef.h>
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <aclapi.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <fstream>
#include <sstream>
#include <chrono>
#include <ctime>
#include <locale>
#include "resource.h"

#pragma comment(lib, "taskschd.lib")
#pragma comment(lib, "comsupp.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")

using namespace std;
namespace fs = std::filesystem;

struct AppEntry {
    wstring name;
    wstring path;
    bool asAdmin;
};

wstring getUsername() {
    wchar_t buf[256];
    DWORD sz = 256;
    GetUserNameW(buf, &sz);
    return wstring(buf);
}

wstring getAppDataDir() {
    wchar_t path[MAX_PATH];
    SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, path);
    return wstring(path) + L"\\GameLauncher";
}

string getCurrentTimestamp() {
    auto now = chrono::system_clock::now();
    time_t t = chrono::system_clock::to_time_t(now);
    char buf[64];
    struct tm tm_info;
    localtime_s(&tm_info, &t);
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm_info);
    return string(buf);
}

void writeLog(const wstring& logPath, const wstring& message) {
    FILE* f = _wfopen(logPath.c_str(), L"a,ccs=UTF-8");
    if (!f) return;
    string ts = getCurrentTimestamp();
    wstring wts(ts.begin(), ts.end());
    wstring line = L"[" + wts + L"] " + message + L"\n";
    fwrite(line.c_str(), sizeof(wchar_t), line.size(), f);
    fclose(f);
}

pair<int, vector<AppEntry>> readConfig(const wstring& configPath) {
    vector<AppEntry> entries;
    int delay = 500;

    FILE* f = _wfopen(configPath.c_str(), L"r,ccs=UTF-8");
    if (!f) return {delay, entries};

    wchar_t buf[2048];
    while (fgetws(buf, 2048, f)) {
        wstring line(buf);
        if (!line.empty() && (line.back() == L'\n' || line.back() == L'\r'))
            line.pop_back();
        if (!line.empty() && line.back() == L'\r')
            line.pop_back();

        if (line.empty() || line[0] == L'#') continue;

        auto eqPos = line.find(L'=');
        if (eqPos == wstring::npos) continue;

        wstring key = line.substr(0, eqPos);
        wstring val = line.substr(eqPos + 1);

        auto trim = [](wstring& s) {
            s.erase(0, s.find_first_not_of(L" \t"));
            if (!s.empty())
                s.erase(s.find_last_not_of(L" \t") + 1);
        };
        trim(key);
        trim(val);

        if (key == L"delay") {
            try { delay = stoi(val); } catch (...) {}
            continue;
        }

        wstring pathPart;
        bool asAdmin = true;

        auto pipePos = val.rfind(L'|');
        if (pipePos != wstring::npos) {
            wstring modePart = val.substr(pipePos + 1);
            trim(modePart);
            pathPart = val.substr(0, pipePos);
            trim(pathPart);
            if (modePart == L"User") asAdmin = false;
        } else {
            pathPart = val;
            trim(pathPart);
        }

        if (pathPart.size() >= 2 && pathPart.front() == L'"' && pathPart.back() == L'"') {
            pathPart = pathPart.substr(1, pathPart.size() - 2);
            entries.push_back({key, pathPart, asAdmin});
        }
    }
    fclose(f);
    return {delay, entries};
}

void writeDefaultConfig(const wstring& configPath) {
    FILE* f = _wfopen(configPath.c_str(), L"w,ccs=UTF-8");
    if (!f) return;
    wstring user = getUsername();
    wstring content =
        L"delay=500\n"
        L"Medal = \"C:\\Users\\" + user + L"\\AppData\\Local\\Medal\\Medal.exe\" | Admin\n"
        L"Minecraft = \"C:\\Program Files (x86)\\Minecraft Launcher\\MinecraftLauncher.exe\" | Admin\n";
    fwrite(content.c_str(), sizeof(wchar_t), content.size(), f);
    fclose(f);
}

bool launchProgram(const wstring& path, bool asAdmin) {
    const wchar_t* verb = asAdmin ? L"runas" : L"open";
    HINSTANCE result = ShellExecuteW(NULL, verb, path.c_str(), NULL, NULL, SW_SHOWNORMAL);
    return (INT_PTR)result > 32;
}

int main() {
    wstring appDataDir = getAppDataDir();
    wstring configPath = appDataDir + L"\\config.txt";
    wstring logPath    = appDataDir + L"\\launcher.log";

    if (!fs::exists(appDataDir)) {
        fs::create_directories(appDataDir);
        writeDefaultConfig(configPath);
    }

    if (!fs::exists(configPath)) {
        writeDefaultConfig(configPath);
    }

    auto [delay, entries] = readConfig(configPath);

    if (entries.empty()) {
        writeLog(logPath, L"Error: config is empty or invalid.");
        return 1;
    }

    writeLog(logPath, L"--- Start ---");

    for (auto& entry : entries) {
        if (!fs::exists(entry.path)) {
            writeLog(logPath, L"[Skip] " + entry.name + L" - not found: " + entry.path);
            continue;
        }

        if (launchProgram(entry.path, entry.asAdmin)) {
            writeLog(logPath, L"[OK] " + entry.name + L" - " + entry.path);
        } else {
            writeLog(logPath, L"[Fail] " + entry.name + L" - " + entry.path);
        }

        Sleep(delay);
    }

    writeLog(logPath, L"--- End ---\n");
    return 0;
}