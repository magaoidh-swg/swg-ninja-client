// SkillObject.h -- one row of datatables/skill/skills.iff ("skill box") as loaded by the Pre-CU client.
//
//
// Recovered layout (object size 0xe0, vtable; the data part SkillData starts at +4 and is 0xdc bytes, default
// constructed, copy-assigned, destroyed)
//   +0x00 vptr           +0x04 prerequisiteSkillsRequiredCount (SKILLS_REQUIRED_COUNT)
//   0x08 vector<const SkillObject*> prerequisiteSkills (SKILLS_REQUIRED, sorted by pointer value)  [getter]
//   +0x14 vector<const SkillObject*> preclusionSkills   (PRECLUSION_SKILLS, sorted by pointer)
//   0x20 vector<ExperiencePair>  prerequisiteExperience (XP_TYPE/XP_COST/XP_CAP, 0x14 bytes each)  [getter]
//   +0x2c vector<pair<string,bool>> prerequisiteSpecies (SPECIES_REQUIRED, flag always true, 0x10 bytes each)
//   +0x38 vector<string> missionsRequired (MISSIONS_REQUIRED, sorted)
//   +0x5c apprenticeshipsRequired   +0x64 moneyRequired   +0x68 jediStateRequired   +0x6c graphType
//   0x70 std::string skillName  [getter]  +0x88 pointsRequired
//   0x90 vector<const SkillObject*> nextSkillBoxes [getter]  +0x9c const SkillObject *prevSkill
//   0xa0 vector<string> commandsProvided (sorted)  +0xac schematicsGranted (sorted)
//   0xb8 schematicsRevoked (sorted)  +0xc4 vector<pair<string,int>> statisticModifiers
//   +0xdc isProfession  +0xdd isTitle  +0xde godOnly  +0xdf isHidden
// Reconstruction note: the binary layout is not reproduced (STLport containers -> std::); semantics and the order of every
// load step are.
#ifndef SWG_SHARED_SKILLSYSTEM_SKILLOBJECT_H
#define SWG_SHARED_SKILLSYSTEM_SKILLOBJECT_H

#include <string>
#include <utility>
#include <vector>

class DataTable;

class SkillObject
{
public:
    typedef std::vector<const SkillObject *>             SkillVector;
    typedef std::pair<int, int>                          XpPair;           // (xp cost, xp cap)
    typedef std::pair<std::string, XpPair>               ExperiencePair;   // (experience type, (cost, cap))
    typedef std::vector<ExperiencePair>                  ExperienceVector;
    typedef std::pair<std::string, int>                  GenericMod;
    typedef std::vector<GenericMod>                      GenericModVector;
    typedef std::vector<std::string>                     StringVector;
    typedef std::pair<std::string, bool>                 SpeciesFlag;
    typedef std::vector<SpeciesFlag>                     SpeciesFlagVector;

    struct SkillData                                      // default-constructed
    {
        SkillData();
        int                  prerequisiteSkillsRequiredCount;   // object +0x04
        SkillVector          prerequisiteSkills;                // +0x08
        SkillVector          preclusionSkills;                  // +0x14
        ExperienceVector     prerequisiteExperience;            // +0x20
        SpeciesFlagVector    prerequisiteSpecies;               // +0x2c
        StringVector         missionsRequired;                  // +0x38
        int                  apprenticeshipsRequired;           // +0x5c
        int                  moneyRequired;                     // +0x64
        int                  jediStateRequired;                 // +0x68
        int                  graphType;                         // +0x6c (default 4)
        std::string          skillName;                         // 0x70 ("UNINITIALIZED SKILL" until load, per)
        int                  pointsRequired;                    // +0x88
        SkillVector          nextSkillBoxes;                    // +0x90
        const SkillObject   *prevSkill;                         // +0x9c
        StringVector         commandsProvided;                  // +0xa0
        StringVector         schematicsGranted;                 // +0xac
        StringVector         schematicsRevoked;                 // +0xb8
        GenericModVector     statisticModifiers;                // +0xc4
        bool                 isProfession;                      // +0xdc
        bool                 isTitle;                           // +0xdd
        bool                 godOnly;                           // +0xde
        bool                 isHidden;                          // +0xdf
    };

    SkillObject();
    virtual ~SkillObject();

    // `skills` is the skills.iff table; returns false (with a Warning) when the column/row is missing.
    bool load(const DataTable &skills, const std::string &skillName);

    int                         getGraphType() const              { return d.graphType; }
    const SkillVector          &getNextSkillBoxes() const         { return d.nextSkillBoxes; }
    const SkillObject          *getPrevSkill() const              { return d.prevSkill; }
    int                         getPointsRequired() const         { return d.pointsRequired; }
    const ExperienceVector     &getPrerequisiteExperienceVector() const { return d.prerequisiteExperience; }
    const ExperiencePair       *getPrerequisiteExperience() const;
    int                         getJediStateRequired() const      { return d.jediStateRequired; }
    const SkillVector          &getPrerequisiteSkills() const     { return d.prerequisiteSkills; }
    const std::string          &getSkillName() const              { return d.skillName; }
    const StringVector         &getCommandsProvided() const       { return d.commandsProvided; }
    const StringVector         &getSchematicsGranted() const      { return d.schematicsGranted; }
    const StringVector         &getSchematicsRevoked() const      { return d.schematicsRevoked; }
    const GenericModVector     &getStatisticModifiers() const     { return d.statisticModifiers; }
    bool                        hasCommand(const std::string &commandName) const;
    const SkillObject          *findCategory() const;
    bool                        isProfession() const              { return d.isProfession; }
    bool                        isTitle() const                   { return d.isTitle; }
    bool                        isGodOnly() const                 { return d.godOnly; }
    bool                        isHidden() const                  { return d.isHidden; }
    bool                        hasNextSkillBoxes() const         { return !d.nextSkillBoxes.empty(); }

    // fields the original keeps without a dedicated getter in this build
    const SkillVector          &getPreclusionSkills() const       { return d.preclusionSkills; }
    const StringVector         &getMissionsRequired() const       { return d.missionsRequired; }
    const SpeciesFlagVector    &getPrerequisiteSpecies() const    { return d.prerequisiteSpecies; }
    int                         getPrerequisiteSkillsRequiredCount() const { return d.prerequisiteSkillsRequiredCount; }
    int                         getApprenticeshipsRequired() const { return d.apprenticeshipsRequired; }
    int                         getMoneyRequired() const          { return d.moneyRequired; }

    // Column names (static std::string initialisers, storage..0199d13c).
    struct Columns
    {
        static const char *const graphType;                 // "GRAPH_TYPE"
        static const char *const name;                      // "NAME"
        static const char *const skillsRequiredCount;       // "SKILLS_REQUIRED_COUNT"
        static const char *const skillsRequired;            // "SKILLS_REQUIRED"
        static const char *const preclusionSkills;          // "PRECLUSION_SKILLS"
        static const char *const xpType;                    // "XP_TYPE"
        static const char *const xpCost;                    // "XP_COST"
        static const char *const xpCap;                     // "XP_CAP"
        static const char *const speciesRequired;           // "SPECIES_REQUIRED"
        static const char *const missionsRequired;          // "MISSIONS_REQUIRED"
        static const char *const jediStateRequired;         // "JEDI_STATE_REQUIRED"
        static const char *const isHidden;                  // "IS_HIDDEN"
        static const char *const functionalDescription;     // "FUNCTIONAL_DESCRIPTION" (declared, never read by load)
        static const char *const professionMultiplier;      // "PROFESSION_MULTIPLIER"  (declared, never read by load)
        static const char *const commands;                  // "COMMANDS"
        static const char *const skillMods;                 // "SKILL_MODS"
        static const char *const title;                     // "TITLE" (declared, never read by load)
        static const char *const pointsRequired;            // "POINTS_REQUIRED"
        static const char *const parent;                    // "PARENT"
        static const char *const godOnly;                   // "GOD_ONLY"
        static const char *const schematicsGranted;         // "SCHEMATICS_GRANTED"
        static const char *const schematicsRevoked;         // "SCHEMATICS_REVOKED"
        static const char *const apprenticeshipsRequired;   // "APPRENTICESHIPS_REQUIRED"
        static const char *const isTitle;                   // "IS_TITLE"
        static const char *const isProfession;              // "IS_PROFESSION"
        static const char *const moneyRequired;             // "MONEY_REQUIRED"
    };

    static const char *const rootSkillName;                 // "skill_system_root"

private:
    void loadPrerequisiteSkills(const DataTable &t, int row);
    void loadPreclusionSkills(const DataTable &t, int row);
    void loadPrerequisiteExperience(const DataTable &t, int row);
    void loadPrerequisiteSpecies(const DataTable &t, int row);
    void loadMissionsRequired(const DataTable &t, int row);
    void loadCommands(const DataTable &t, int row);
    void loadSchematicsGranted(const DataTable &t, int row);
    void loadSchematicsRevoked(const DataTable &t, int row);
    void loadStatisticModifiers(const DataTable &t, int row);
    void connectLinks(const DataTable &t, const std::string &parentName);

    SkillData d;
    SkillObject(const SkillObject &);
    SkillObject &operator=(const SkillObject &);
};

#endif
