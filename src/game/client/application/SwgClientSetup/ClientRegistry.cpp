// ClientRegistry.cpp -- see ClientRegistry.h.
#include "ClientRegistry.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace
{
    const wchar_t *const s_keyName = L"Software\\Sony Online Entertainment\\StarWarsGalaxies\\SwgClient";
    const REGSAM s_access = 0x2001f;   // KEY_READ | KEY_SET_VALUE | KEY_CREATE_SUB_KEY, as passed by the original
    const wchar_t *s_messageBoxKeyName = nullptr;

    // ATL::CRegKey::QueryDWORDValue: ERROR_SUCCESS only for a 4-byte value
    LONG queryDword(HKEY key, const wchar_t *name, DWORD &value)
    {
        DWORD type = 0;
        DWORD size = sizeof(value);
        LONG result = RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<BYTE *>(&value), &size);
        if (result == ERROR_SUCCESS && type != REG_DWORD)
            result = ERROR_INVALID_DATA;
        return result;
    }
}

namespace ClientRegistry
{

const wchar_t *getKeyName()
{
    return s_keyName;
}

bool hasValue(const wchar_t *name)
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, s_keyName, 0, s_access, &key) != ERROR_SUCCESS)
        key = nullptr;
    DWORD value = 0;
    const LONG result = key ? queryDword(key, name, value) : ERROR_INVALID_HANDLE;
    if (key)
        RegCloseKey(key);
    return result == ERROR_SUCCESS;
}

unsigned long getValue(const wchar_t *name)
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, s_keyName, 0, s_access, &key) != ERROR_SUCCESS)
        key = nullptr;
    DWORD value = 0;
    if (key)
    {
        queryDword(key, name, value);
        RegCloseKey(key);
    }
    return value;
}

void setValue(const wchar_t *name, unsigned long value)
{
    HKEY key = nullptr;
    DWORD disposition = 0;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, s_keyName, 0, nullptr, 0, s_access, nullptr, &key, &disposition) != ERROR_SUCCESS)
        return;
    const DWORD data = value;
    RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE *>(&data), sizeof(data));
    RegCloseKey(key);
}

bool getSendCrashLogs()
{
    return getValue(L"SendCrashLogs") != 0;
}

void setSendCrashLogs(bool send)
{
    setValue(L"SendCrashLogs", send ? 1u : 0u);
}

bool getSendHardwareInformation()
{
    return getValue(L"SendHardwareInformation") != 0;
}

void setSendHardwareInformation(bool send)
{
    setValue(L"SendHardwareInformation", send ? 1u : 0u);
}

void setMessageBoxKeyName(const wchar_t *keyName)
{
    s_messageBoxKeyName = keyName;
}

const wchar_t *getMessageBoxKeyName()
{
    return s_messageBoxKeyName;
}

}
