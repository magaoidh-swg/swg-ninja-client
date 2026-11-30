// see ClientMemoryLimit.h
#include "ClientMemoryLimit.h"
#include "MemoryManager.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

// test eax, eax; jbe fail; cmp eax, 0x20; jae fail; then the digit loop (movsx eax, al; lea ecx, [ecx + ecx*4]; lea ecx, [eax + ecx*2 - 0x30])
bool ClientMemoryLimit::parseEnvironmentValue(const char *value, uint32_t length, int &megabytes)
{
    if (length == 0 || length >= 0x20 || !value)
        return false;
    uint32_t number = 0;
    for (const char *c = value; *c; ++c)
    {
        if (*c < '0' || *c > '9')                             // cmp al, 0x30; jl / cmp al, 0x39; jg (signed bytes)
            return false;
        number = static_cast<uint32_t>(static_cast<int>(*c)) + number * 10u - 0x30u;
    }
    megabytes = static_cast<int>(number);
    return true;
}

// mov eax, [dwTotalPhys]; shr eax, 2; lea eax, [eax + eax*2]; shr eax, 0x14; cmp eax, 0xfa; jge; ... cmp eax, 0x2ee; jle
int ClientMemoryLimit::selectFromPhysicalMemory(uint32_t totalPhysicalBytes)
{
    const int megabytes = static_cast<int>(((totalPhysicalBytes >> 2) * 3u) >> 20);
    if (megabytes < 0xfa)
        return 0xfa;
    return megabytes > 0x2ee ? 0x2ee : megabytes;
}

bool ClientMemoryLimit::installFromEnvironment()
{
    char buffer[0x20];
    const DWORD length = GetEnvironmentVariableA("SWGCLIENT_MEMORY_SIZE_MB", buffer, sizeof(buffer));
    int megabytes = 0;
    if (!parseEnvironmentValue(buffer, length, megabytes))
        return false;
    MemoryManager::setLimit(megabytes, false, false);
    return true;
}

void ClientMemoryLimit::installFromPhysicalMemory()
{
    MEMORYSTATUS status;
    status.dwLength = sizeof(status);
    GlobalMemoryStatus(&status);
    MemoryManager::setLimit(selectFromPhysicalMemory(static_cast<uint32_t>(status.dwTotalPhys)), false, false);
}

void ClientMemoryLimit::install()
{
    if (!installFromEnvironment())
        installFromPhysicalMemory();
}
