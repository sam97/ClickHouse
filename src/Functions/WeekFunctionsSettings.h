#pragma once

#include <Core/SettingsEnums.h>
#include <DataTypes/IDataType.h>
#include <Interpreters/Context_fwd.h>
#include <Common/DateLUTImpl.h>
#include <Common/SipHash.h>

namespace DB
{

/// The `week_functions_starting_day`, `week_functions_range` and `week_functions_first_week_of_year` settings.
/// They apply to week functions called without an explicit `mode` argument: each setting that is not `'auto'`
/// replaces its part of the function's default mode, and the parts left at `'auto'` keep the values of that mode.
struct WeekFunctionsSettings
{
    WeekFunctionsStartingDay starting_day;
    WeekFunctionsRange range;
    WeekFunctionsFirstWeekOfYear first_week_of_year;

    explicit WeekFunctionsSettings(const ContextPtr & context);

    /// The first day of the week, 1 = Monday ... 7 = Sunday: `week_functions_starting_day`, or `default_first_weekday`
    /// if it is `'auto'`.
    [[nodiscard]] UInt8 firstWeekday(UInt8 default_first_weekday) const;

    /// `spec` with the settings that are not `'auto'` applied.
    [[nodiscard]] WeekSpec apply(WeekSpec spec) const;

    /// `spec` with `week_functions_starting_day` applied, if it is not `'auto'`. The other two settings number weeks,
    /// not days, so they don't apply to `toDayOfWeek`.
    [[nodiscard]] WeekDaySpec apply(WeekDaySpec spec) const;

    bool operator==(const WeekFunctionsSettings &) const = default;
};

/// `context`, or its copy with the `week_functions_*` settings of the server: the settings that the values of the partition key
/// of a part are computed with.
ContextPtr withServerWeekFunctionsSettings(const ContextPtr & context);

class IFunctionBase;

/// A function that resolves the `week_functions_*` settings when it is built. Two builds of the same expression, one with
/// the settings of the server (a table key) and one with the settings of a query, can then compute different values,
/// though they have the same name. The index analysis must not take one for the other, see `KeyCondition` and `matchTrees`.
/// Such a function also hashes the rule it resolved in `updateHash`, as a function that captures a setting must.
class IWeekSettingsDependentFunction
{
public:
    /// Adds the rule for weeks that a call with arguments of these types follows to `hash`. A call that doesn't depend on
    /// the settings, for example one that passes `mode`, adds nothing.
    virtual void updateHashOfWeekRule(SipHash & hash, const DataTypes & arguments) const = 0;

protected:
    ~IWeekSettingsDependentFunction() = default;
};

void updateHashOfWeekSpec(SipHash & hash, const WeekSpec & spec);
void updateHashOfWeekSpec(SipHash & hash, const WeekDaySpec & spec);

/// Adds the rule for weeks of `function` to `hash`, if it is an `IWeekSettingsDependentFunction`.
void updateHashOfWeekRule(SipHash & hash, const IFunctionBase & function);

/// Whether two builds of a function follow the same rule for weeks.
bool haveSameWeekRule(const IFunctionBase & lhs, const IFunctionBase & rhs);

}
