    // ---- hand-written part (extra/SharedObjectTemplate.*.inc)
    virtual SharedObjectTemplate *asSharedObjectTemplate();
    virtual SharedObjectTemplate const *asSharedObjectTemplate() const;
    virtual void preloadAssets() const;
    virtual void garbageCollect() const;
    bool hasPreloadedAssets() const { return (bool)m_clientAssets; }
    // the client data loader of postLoad (sets it; the client binds ClientDataTemplateList::fetch)
    typedef const class SharedObjectTemplateClientData *(*ClientDataLoader)(const char *clientDataFileName);
    static void setClientDataLoader(ClientDataLoader loader);
    static ClientDataLoader getClientDataLoader();
    const SharedObjectTemplateClientData *getClientData() const;           // +0x350 (null: no client data file, or no loader at postLoad)
    // 0x348 / +0x34c as postLoad resolved them (null: no file name, or the descriptor lists were not installed)
    const class SlotDescriptor *getSlotDescriptor() const { return static_cast<const SlotDescriptor *>(m_slotDescriptor); }
    const class ArrangementDescriptor *getArrangementDescriptor() const { return static_cast<const ArrangementDescriptor *>(m_arrangementDescriptor); }
