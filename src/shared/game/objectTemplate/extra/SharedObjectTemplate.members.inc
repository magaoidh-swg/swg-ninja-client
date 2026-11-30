
    // 8-byte holder at +0x354 created by preloadAssets: { AppearanceTemplate*
    // PortalPropertyTemplate* } fetched from appearanceFilename / portalLayoutFilename.
    struct ClientAssets { void *appearanceTemplate; void *portalPropertyTemplate; };
    mutable std::unique_ptr<ClientAssets> m_clientAssets;             // +0x354
    void *m_slotDescriptor = 0;                             // +0x348 (SlotDescriptor*, resolved in postLoad)
    void *m_arrangementDescriptor = 0;                      // +0x34c (ArrangementDescriptor*, resolved in postLoad)
    void *m_clientData = 0;                                 // 0x350 (SharedObjectTemplateClientData*, via hook)
