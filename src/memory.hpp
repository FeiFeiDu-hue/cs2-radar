#pragma once
#include <Windows.h>
#include <TlHelp32.h>
#include <string>
#include <optional>
#include <vector>
#include <cstdint>

class ProcessMemory {
public:
    ~ProcessMemory() { detach(); }

    bool attach(const wchar_t* exe_name) {
        detach();
        DWORD pid = find_pid(exe_name);
        if (!pid) return false;
        hProcess = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
        if (!hProcess) return false;

        auto modules = enum_modules(pid);
        for (auto& m : modules) {
            if (_wcsicmp(m.name.c_str(), L"client.dll") == 0) {
                client_base = m.base;
                break;
            }
        }
        if (!client_base) { detach(); return false; }
        return true;
    }

    void detach() {
        if (hProcess) { CloseHandle(hProcess); hProcess = nullptr; }
        client_base = 0;
    }

    bool attached() const { return hProcess != nullptr && client_base != 0; }

    template <typename T>
    std::optional<T> read(uintptr_t address) const {
        if (!hProcess || address == 0) return std::nullopt;
        T value{};
        SIZE_T bytes_read = 0;
        if (!ReadProcessMemory(hProcess, reinterpret_cast<LPCVOID>(address), &value, sizeof(T), &bytes_read) || bytes_read != sizeof(T)) {
            return std::nullopt;
        }
        return value;
    }

    uintptr_t module_base() const { return client_base; }

private:
    HANDLE hProcess = nullptr;
    uintptr_t client_base = 0;

    static DWORD find_pid(const wchar_t* exe_name) {
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return 0;
        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        DWORD pid = 0;
        if (Process32FirstW(snap, &pe)) {
            do {
                if (_wcsicmp(pe.szExeFile, exe_name) == 0) { pid = pe.th32ProcessID; break; }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
        return pid;
    }

    struct ModuleInfo { std::wstring name; uintptr_t base; };
    static std::vector<ModuleInfo> enum_modules(DWORD pid) {
        std::vector<ModuleInfo> result;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if (snap == INVALID_HANDLE_VALUE) return result;
        MODULEENTRY32W me{};
        me.dwSize = sizeof(me);
        if (Module32FirstW(snap, &me)) {
            do {
                result.push_back({ me.szModule, reinterpret_cast<uintptr_t>(me.modBaseAddr) });
            } while (Module32NextW(snap, &me));
        }
        CloseHandle(snap);
        return result;
    }
};