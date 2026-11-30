// SetupSharedGame.h -- sharedGame library installation.
//
#ifndef SWG_SHARED_GAME_DATA_SETUPSHAREDGAME_H
#define SWG_SHARED_GAME_DATA_SETUPSHAREDGAME_H

class ConfigFile;
class TreeFile;

class SetupSharedGame
{
public:
    class Data
    {
    public:
        Data();
        void setUseGameScheduler(bool useIt) { m_useGameScheduler = useIt; }
        bool getUseGameScheduler() const { return m_useGameScheduler; }
        void setUseMountValidScaleRangeTable(bool useIt) { m_useMountValidScaleRangeTable = useIt; }
        bool getUseMountValidScaleRangeTable() const { return m_useMountValidScaleRangeTable; }
        void setUseWearableAppearanceMap(bool useIt) { m_useWearableAppearanceMap = useIt; }
        bool getUseWearableAppearanceMap() const { return m_useWearableAppearanceMap; }
        void setUseClientCombatManagerSupport(bool useIt) { m_useClientCombatManagerSupport = useIt; }
        bool getUseClientCombatManagerSupport() const { return m_useClientCombatManagerSupport; }

        // Reconstruction addition (not in the original Data): the original's TreeFileFactory opens files through the static TreeFile class; here
        // TreeFile is an instance owned by the client, so the caller hands it in.  Null (the default, and every test that installs
        // LocalizationManager itself) leaves the LocalizationManager step UNIMPLEMENTED.
        void setLocalizationTreeFile(const TreeFile *treeFile) { m_localizationTreeFile = treeFile; }
        const TreeFile *getLocalizationTreeFile() const { return m_localizationTreeFile; }

        // Reconstruction addition: swg_shared_game_customization links swg_shared_game_data, so SetupSharedGame cannot call the three customization managers
        // directly.  The application hands in the three installs (CustomizationManager::install, SharedImageDesignerManager::install
        // AssetCustomizationManager::install with the file name of the original); SetupSharedGame::install calls each at its original place.  A null function
        // leaves that step UNIMPLEMENTED (the tests that install SetupSharedGame without the customization library).
        typedef void (*InstallFunction)();
        void setCustomizationInstallFunctions(InstallFunction customizationManager, InstallFunction sharedImageDesignerManager, InstallFunction assetCustomizationManager)
        {
            m_installCustomizationManager = customizationManager;
            m_installSharedImageDesignerManager = sharedImageDesignerManager;
            m_installAssetCustomizationManager = assetCustomizationManager;
        }
        InstallFunction getInstallCustomizationManager() const { return m_installCustomizationManager; }
        InstallFunction getInstallSharedImageDesignerManager() const { return m_installSharedImageDesignerManager; }
        InstallFunction getInstallAssetCustomizationManager() const { return m_installAssetCustomizationManager; }

        void *m_debugBadStringsFunc;                                    // +0 (void(*)(StringId const &, bool))
    private:
        bool m_useGameScheduler;                                        // +4
        bool m_useMountValidScaleRangeTable;                            // +5
        bool m_useWearableAppearanceMap;                                // +6
        bool m_useClientCombatManagerSupport;                           // +7
        const TreeFile *m_localizationTreeFile;                         // reconstruction addition (see setLocalizationTreeFile)
        InstallFunction m_installCustomizationManager;                  // reconstruction addition (see setCustomizationInstallFunctions)
        InstallFunction m_installSharedImageDesignerManager;
        InstallFunction m_installAssetCustomizationManager;
    };

    static void install(const Data &data, const ConfigFile &config);
    static void remove();
    static bool isInstalled();
};

#endif
