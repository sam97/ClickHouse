#include <Functions/WeekFunctionsSettings.h>

#include <Core/Settings.h>
#include <Functions/IFunctionAdaptors.h>
#include <Interpreters/Context.h>

namespace DB
{

namespace Setting
{
    extern const SettingsWeekFunctionsStartingDay week_functions_starting_day;
    extern const SettingsWeekFunctionsRange week_functions_range;
    extern const SettingsWeekFunctionsFirstWeekOfYear week_functions_first_week_of_year;
}

/// The day values of the setting number the days as `WeekSpec` and `WeekDaySpec` do.
static_assert(static_cast<UInt8>(WeekFunctionsStartingDay::MONDAY) == 1);
static_assert(static_cast<UInt8>(WeekFunctionsStartingDay::SUNDAY) == 7);

WeekFunctionsSettings::WeekFunctionsSettings(const ContextPtr & context)
    : starting_day(context->getSettingsRef()[Setting::week_functions_starting_day])
    , range(context->getSettingsRef()[Setting::week_functions_range])
    , first_week_of_year(context->getSettingsRef()[Setting::week_functions_first_week_of_year])
{
}

UInt8 WeekFunctionsSettings::firstWeekday(UInt8 default_first_weekday) const
{
    return starting_day == WeekFunctionsStartingDay::AUTO ? default_first_weekday : static_cast<UInt8>(starting_day);
}

WeekSpec WeekFunctionsSettings::apply(WeekSpec spec) const
{
    spec.first_weekday = firstWeekday(spec.first_weekday);

    switch (range)
    {
        case WeekFunctionsRange::AUTO:
            break;
        case WeekFunctionsRange::ZERO_TO_53:
            spec.week_year = false;
            break;
        case WeekFunctionsRange::ONE_TO_53:
            spec.week_year = true;
            break;
    }

    switch (first_week_of_year)
    {
        case WeekFunctionsFirstWeekOfYear::AUTO:
            break;
        case WeekFunctionsFirstWeekOfYear::FIRST_FULL_WEEK:
            spec.first_week_rule = FirstWeekRule::FirstFullWeek;
            break;
        case WeekFunctionsFirstWeekOfYear::FOUR_OR_MORE_DAYS:
            spec.first_week_rule = FirstWeekRule::FourOrMoreDays;
            break;
        case WeekFunctionsFirstWeekOfYear::CONTAINS_JANUARY_1:
            spec.first_week_rule = FirstWeekRule::ContainsJanuary1;
            break;
    }

    return spec;
}

WeekDaySpec WeekFunctionsSettings::apply(WeekDaySpec spec) const
{
    spec.first_weekday = firstWeekday(spec.first_weekday);
    return spec;
}

ContextPtr withServerWeekFunctionsSettings(const ContextPtr & context)
{
    const ContextPtr global_context = context->getGlobalContext();
    if (WeekFunctionsSettings(context) == WeekFunctionsSettings(global_context))
        return context;

    auto copy = Context::createCopy(context);
    const auto & server_settings = global_context->getSettingsRef();
    for (const auto * name : {"week_functions_starting_day", "week_functions_range", "week_functions_first_week_of_year"})
        copy->setSetting(name, server_settings.get(name));
    return copy;
}

void updateHashOfWeekSpec(SipHash & hash, const WeekSpec & spec)
{
    hash.update(spec.first_weekday);
    hash.update(spec.week_year);
    hash.update(static_cast<UInt8>(spec.first_week_rule));
}

void updateHashOfWeekSpec(SipHash & hash, const WeekDaySpec & spec)
{
    hash.update(spec.first_weekday);
    hash.update(spec.zero_based);
}

void updateHashOfWeekRule(SipHash & hash, const IFunctionBase & function)
{
    /// The week functions are `IFunction`s, built into an `IFunctionBase` by `FunctionToFunctionBaseAdaptor`.
    const auto * adaptor = typeid_cast<const FunctionToFunctionBaseAdaptor *>(&function);
    if (!adaptor)
        return;
    if (const auto * dependent = dynamic_cast<const IWeekSettingsDependentFunction *>(adaptor->getFunction().get()))
    {
        hash.update(function.getName());
        dependent->updateHashOfWeekRule(hash, adaptor->getArgumentTypes());
    }
}

bool haveSameWeekRule(const IFunctionBase & lhs, const IFunctionBase & rhs)
{
    SipHash lhs_hash;
    updateHashOfWeekRule(lhs_hash, lhs);
    SipHash rhs_hash;
    updateHashOfWeekRule(rhs_hash, rhs);
    return lhs_hash.get128() == rhs_hash.get128();
}

}
