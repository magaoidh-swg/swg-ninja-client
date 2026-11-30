// MovementTable.cpp -- see MovementTable.h.  Every function below follows the original's code instruction by instruction.
#include "MovementTable.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "UtilityDiag.h"
#include "X87Math.h"

using X87Math::d;
using X87Math::f;

namespace
{
    int s_stateMoveLimit[MovementTable::NumberOfStates];            // all 2 = fast after install
    std::map<signed char, float> s_stateMovementRateModifiers;
    bool s_installed;

    const char *const cs_stateRateModifierFilename = "datatables/movement/state_rate_modifiers.iff";

    bool hasState(uint64_t states, int state) { return ((static_cast<uint64_t>(1) << state) & states) != 0; }
}

void MovementTable::install(const std::string &stateFileName)
{
    DataTable *table = DataTableManager::getTable(stateFileName, true);
    if (!table)
        UtilityDiag::fatal("Couldn't open movement state datatable [%s]", stateFileName.c_str());

    for (int i = 0; i < NumberOfStates; ++i)
        s_stateMoveLimit[i] = 2;
    const int rowCount = table->getNumRows();
    for (int row = 0; row < rowCount; ++row)
    {
        const signed char state = static_cast<signed char>(table->getIntValue(std::string("state"), row));
        if (state < 0 || state >= NumberOfStates)
            UtilityDiag::fatal("MovementTable::install: state %d of [%s] row %d is out of range", static_cast<int>(state), stateFileName.c_str(), row);
        s_stateMoveLimit[state] = table->getIntValue(std::string("maxSpeedCategory"), row);
    }
    DataTableManager::close(stateFileName);

    s_stateMovementRateModifiers.clear();
    const std::string rateFile(cs_stateRateModifierFilename);
    table = DataTableManager::getTable(rateFile, true);
    if (!table)
        UtilityDiag::fatal("Couldn't open state movement rate modifier datatable [%s].", cs_stateRateModifierFilename);
    const int rateRows = table->getNumRows();
    for (int row = 0; row < rateRows; ++row)
    {
        const signed char state = static_cast<signed char>(table->getIntValue(std::string("state"), row));
        const float modifier = table->getFloatValue(std::string("movementRateModifier"), row);
        s_stateMovementRateModifiers.insert(std::map<signed char, float>::value_type(state, modifier));   // an existing key wins
    }
    DataTableManager::close(rateFile);
    s_installed = true;
}

bool MovementTable::isInstalled() { return s_installed; }

void MovementTable::remove()
{
    s_stateMovementRateModifiers.clear();
    for (int i = 0; i < NumberOfStates; ++i)
        s_stateMoveLimit[i] = 0;
    s_installed = false;
}

int MovementTable::getStateMoveLimit(int state) { return (state >= 0 && state < NumberOfStates) ? s_stateMoveLimit[state] : 0; }

bool MovementTable::getStateRateModifier(int state, float &modifier)
{
    const std::map<signed char, float>::const_iterator it = s_stateMovementRateModifiers.find(static_cast<signed char>(state));
    if (it == s_stateMovementRateModifiers.end())
        return false;
    modifier = it->second;
    return true;
}

MovementTable::MovementTable(const std::string &fileName, const std::string &templateName)
: m_postures(new std::map<signed char, Rates>)
{
    DataTable *table = DataTableManager::getTable(fileName, true);
    if (!table)
    {
        delete m_postures;
        m_postures = nullptr;
        UtilityDiag::fatal("Couldn't open movement datatable [%s] for template [%s]", fileName.c_str(), templateName.c_str());
    }
    for (int i = 0; i < NumberOfLocomotions; ++i)
        m_locomotionPostures[i] = -1;

    const int rowCount = table->getNumRows();
    for (int row = 0; row < rowCount; ++row)
    {
        const signed char posture = static_cast<signed char>(table->getIntValue(std::string("posture"), row));
        Rates rates;
        rates.stationary = static_cast<signed char>(table->getIntValue(std::string("stationary"), row));
        rates.slow = static_cast<signed char>(table->getIntValue(std::string("slow"), row));
        rates.fast = static_cast<signed char>(table->getIntValue(std::string("fast"), row));
        rates.move = table->getFloatValue(std::string("movementScale"), row);
        rates.accel = table->getFloatValue(std::string("accelerationScale"), row);
        rates.turn = table->getFloatValue(std::string("turnScale"), row);
        rates.canSeeHeightMod = table->getFloatValue(std::string("canSeeHeightMod"), row);
        (*m_postures)[posture] = rates;   // operator

        const signed char locomotions[3] = { rates.stationary, rates.slow, rates.fast };
        for (int i = 0; i < 3; ++i)
        {
            if (locomotions[i] == -1)
                continue;
            if (locomotions[i] < 0 || locomotions[i] >= NumberOfLocomotions)
                UtilityDiag::fatal("MovementTable [%s]: locomotion %d of row %d is out of range", fileName.c_str(), static_cast<int>(locomotions[i]), row);
            m_locomotionPostures[locomotions[i]] = posture;
        }
    }
}

MovementTable::~MovementTable()
{
    delete m_postures;
}

// the lookup shared by all accessors: std::map::find (the inlined lower_bound + key check)
const MovementTable::Rates *MovementTable::findRates(int posture) const
{
    const std::map<signed char, Rates>::const_iterator it = m_postures->find(static_cast<signed char>(posture));
    return it == m_postures->end() ? nullptr : &it->second;
}

MovementTable::eLocomotionSpeed MovementTable::getLocomotionData(int locomotion, signed char &o_posture) const
{
    if (locomotion < 0 || locomotion >= NumberOfLocomotions)
        return kInvalid;
    o_posture = m_locomotionPostures[locomotion];
    if (o_posture == -1)
        return kInvalid;
    return getPostureSpeed(o_posture, locomotion);
}

MovementTable::eLocomotionSpeed MovementTable::getPostureSpeed(int posture, int locomotion) const
{
    if (posture < 0 || posture >= NumberOfPostures)
        return kInvalid;
    const Rates *rates = findRates(posture);
    if (!rates)
        return kInvalid;   // the original reads the uninitialised header node here
    if (rates->fast == static_cast<signed char>(locomotion))
        return kFast;
    return rates->slow == static_cast<signed char>(locomotion) ? kSlow : kStationary;
}

// the lowest limit of every state present in the mask, capped by the requested speed
MovementTable::eLocomotionSpeed MovementTable::adjustSpeedForStates(eLocomotionSpeed speed, uint64_t states)
{
    int result = speed;
    if (states != 0)
    {
        for (int i = 0; i < NumberOfStates; ++i)
            if (hasState(states, i) && s_stateMoveLimit[i] < result)
                result = s_stateMoveLimit[i];
    }
    return static_cast<eLocomotionSpeed>(result);
}

void MovementTable::adjustTwoSpeedsForStates(uint64_t states, int &speed1, int &speed2)
{
    if (states == 0)
        return;
    for (int i = 0; i < NumberOfStates; ++i)
    {
        if (!hasState(states, i))
            continue;
        const int limit = s_stateMoveLimit[i];
        if (limit < speed1)
            speed1 = limit;
        if (limit < speed2)
            speed2 = limit;
    }
}

// product of the movement rate modifiers of all states present in the mask (a float store after every multiplication)
float MovementTable::getMovementRateModifierForStates(uint64_t states)
{
    float modifier = 1.0f;
    if (states != 0)
    {
        for (int i = 0; i < NumberOfStates; ++i)
        {
            if (!hasState(states, i))
                continue;
            const std::map<signed char, float>::const_iterator it = s_stateMovementRateModifiers.find(static_cast<signed char>(i));
            if (it != s_stateMovementRateModifiers.end())
                modifier = f(d(modifier) * d(it->second));
        }
    }
    return modifier;
}

int MovementTable::getLocomotion(int posture, uint64_t states, eLocomotionSpeed speed) const
{
    if (posture < 0 || posture >= NumberOfPostures)
        return -1;
    const Rates *rates = findRates(posture);
    if (!rates)
        return -1;
    const int adjusted = adjustSpeedForStates(speed, states);
    switch (speed)
    {
    case kStationary:
        return rates->stationary;
    case kSlow:
        if (0 < adjusted)
            return rates->slow;
        break;
    case kFast:
        if (1 < adjusted)
            return rates->fast;
        break;
    default:
        break;
    }
    return -1;
}

void MovementTable::getAllLocomotions(int posture, uint64_t states, int &fastLocomotion, int &slowLocomotion, int &stationaryLocomotion) const
{
    fastLocomotion = -1;
    slowLocomotion = -1;
    stationaryLocomotion = -1;
    if (posture < 0 || posture >= NumberOfPostures)
        return;
    const Rates *rates = findRates(posture);
    if (!rates)
        return;
    if (1 < adjustSpeedForStates(kFast, states))
        fastLocomotion = rates->fast;
    if (0 < adjustSpeedForStates(kSlow, states))
        slowLocomotion = rates->slow;
    stationaryLocomotion = rates->stationary;
}

bool MovementTable::getRates(int posture, float &moveScale, float &accelScale, float &turnScale) const
{
    if (posture < 0 || posture >= NumberOfPostures)
        return false;
    const Rates *rates = findRates(posture);
    if (!rates)
        return false;
    moveScale = rates->move;
    turnScale = rates->turn;
    accelScale = rates->accel;
    return true;
}

bool MovementTable::hasMovingLocomotion(int posture, uint64_t states) const
{
    if (posture < 0 || posture >= NumberOfPostures)
        return false;
    if (adjustSpeedForStates(kFast, states) == kStationary)
        return false;
    const Rates *rates = findRates(posture);
    if (!rates)
        return false;
    return !(rates->fast == -1 && rates->slow == -1);
}

float MovementTable::getSlowMoveRate(int posture, uint64_t states) const
{
    if (posture < 0 || posture >= NumberOfPostures || adjustSpeedForStates(kSlow, states) < kSlow)
        return 0.0f;
    const Rates *rates = findRates(posture);
    if (!rates)
        return 0.0f;
    const float baseRate = (rates->slow == -1) ? 0.0f : rates->move;
    return f(d(getMovementRateModifierForStates(states)) * d(baseRate));
}

float MovementTable::getFastMoveRate(int posture, uint64_t states) const
{
    if (posture < 0 || posture >= NumberOfPostures || adjustSpeedForStates(kFast, states) <= kSlow)
        return 0.0f;
    const Rates *rates = findRates(posture);
    if (!rates)
        return 0.0f;
    const float baseRate = (rates->fast == -1) ? 0.0f : rates->move;
    return f(d(getMovementRateModifierForStates(states)) * d(baseRate));
}

// no posture range check in the original, only the map lookup
void MovementTable::getAllMovementRateScales(int posture, uint64_t states, float &slowMoveRateScale, float &fastMoveRateScale,
                                             float &accelerationScale, float &turnScale) const
{
    const Rates *rates = findRates(posture);
    if (!rates)
    {
        slowMoveRateScale = 0.0f;
        fastMoveRateScale = 0.0f;
        accelerationScale = 0.0f;
        turnScale = 0.0f;
        return;
    }
    accelerationScale = rates->accel;
    turnScale = rates->turn;
    slowMoveRateScale = (rates->slow == -1) ? 0.0f : rates->move;
    fastMoveRateScale = (rates->fast == -1) ? 0.0f : rates->move;

    int slowSpeed = kSlow;
    int fastSpeed = kFast;
    adjustTwoSpeedsForStates(states, slowSpeed, fastSpeed);
    slowMoveRateScale = f((slowSpeed >= 1 ? 1.0 : 0.0) * d(slowMoveRateScale));
    fastMoveRateScale = f((fastSpeed >= 2 ? 1.0 : 0.0) * d(fastMoveRateScale));
    const double modifier = d(getMovementRateModifierForStates(states));
    slowMoveRateScale = f(modifier * d(slowMoveRateScale));
    fastMoveRateScale = f(modifier * d(fastMoveRateScale));
}

float MovementTable::getCanSeeHeightMod(int posture, uint64_t) const
{
    if (posture < 0 || posture >= NumberOfPostures)
        return 1.0f;
    const Rates *rates = findRates(posture);
    return rates ? rates->canSeeHeightMod : 1.0f;
}
