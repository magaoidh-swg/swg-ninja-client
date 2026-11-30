// ClientRegistry.h -- the registry values of SwgClientSetup (SWGEmu_Setup.exe 0.0.171.845).
//
// All values are REG_DWORD under HKEY_CURRENT_USER\Software\Sony Online Entertainment\StarWarsGalaxies\SwgClient (the key is created on the
// first write, with KEY_READ | KEY_SET_VALUE | KEY_CREATE_SUB_KEY like the original's ATL::CRegKey::Create):
//   SendCrashLogs                    1 = send the crash dumps found in the client directory (crash-log wizard, Debug page)
//   SendHardwareInformation          1 = send the machine description when it changes; a missing value starts the wizard (launcher mode)
//   HardwareInformationCrc           CRC-32 of the last machine description sent / seen
//   MachineRequirementsDisplayCount  how often the minimum-requirements warning was shown (shown while < 3; reset when the hardware changes)
//   <MessageBox2 value name>         "ATI Catalyst 4.8", "NVidia 2700", "NVidia 5216": 1 once "Do not show this warning again" was ticked
// The original reads with RegOpenKeyExW/RegQueryValueExW and writes with RegCreateKeyExW/RegSetValueExW (through MSLU).
#ifndef SWG_CLIENT_SETUP_CLIENT_REGISTRY_H
#define SWG_CLIENT_SETUP_CLIENT_REGISTRY_H

namespace ClientRegistry
{
    const wchar_t *getKeyName();                        // "Software\\Sony Online Entertainment\\StarWarsGalaxies\\SwgClient"
    bool hasValue(const wchar_t *name);                 // true when the DWORD value can be read
    unsigned long getValue(const wchar_t *name);
    void setValue(const wchar_t *name, unsigned long value);
    bool getSendCrashLogs();
    void setSendCrashLogs(bool send);
    bool getSendHardwareInformation();
    void setSendHardwareInformation(bool send);

    // the "do not ask again" values of MessageBox2 live under a key set by InitInstance (the same SwgClient key)
    void setMessageBoxKeyName(const wchar_t *keyName);
    const wchar_t *getMessageBoxKeyName();
}

#endif
