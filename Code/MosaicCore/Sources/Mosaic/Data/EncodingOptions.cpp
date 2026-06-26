#include "Mosaic/Data/EncodingOptions.hpp"

#include <nlohmann/json.hpp>

namespace Mosaic::Data
{
    Optional<String> EncodingOptionRegistry::findCanonicalKey(String const& key) const
    {
        auto it = definitions.find(key);
        if (it != definitions.end())
        {
            return it->first;
        }
        return Optional<String>();
    }

    Result<EncodingOptionValue, String> EncodingOptionRegistry::coerceStringToValue(String const& key, String const& value, Optional<EncodingOptionType> defType) const
    {
        EncodingOptionType type = defType.hasValue() ? defType.getValue() : EncodingOptionType::String;

        if (!defType.hasValue())
        {
            String lower = StringUtilities::toLower(value);
            if (lower == "true" || lower == "false")
            {
                return EncodingOptionValue(lower == "true");
            }

            auto iv64 = StringUtilities::tryParseInt64(value);
            if (iv64.hasValue())
            {
                return EncodingOptionValue(static_cast<int64>(*iv64));
            }

            auto dv = StringUtilities::tryParseDouble(value);
            if (dv.hasValue())
            {
                return EncodingOptionValue(static_cast<double>(*dv));
            }
            return EncodingOptionValue(value);
        }

        switch (type)
        {
            case EncodingOptionType::Bool:
            {
                String lower = StringUtilities::toLower(value);
                if (lower == "true" || lower == "false")
                {
                    return EncodingOptionValue(lower == "true");
                }
                return makeError<EncodingOptionValue, String>(String("Invalid boolean for ") + key);
            }
            case EncodingOptionType::Integer:
            {
                auto iv = StringUtilities::tryParseInt64(value);
                if (iv.hasValue())
                {
                    return EncodingOptionValue(static_cast<int64>(*iv));
                }
                return makeError<EncodingOptionValue, String>(String("Invalid integer for ") + key);
            }
            case EncodingOptionType::Float:
            {
                auto dv = StringUtilities::tryParseDouble(value);
                if (dv.hasValue())
                {
                    return EncodingOptionValue(static_cast<double>(*dv));
                }
                return makeError<EncodingOptionValue, String>(String("Invalid float for ") + key);
            }
            case EncodingOptionType::String:
            {
                return EncodingOptionValue(value);
            }
        }
        return makeError<EncodingOptionValue, String>(String("Invalid type for ") + key);
    }

    Result<HashMap<String, EncodingOptionValue>, String> EncodingOptionRegistry::parseOptionsJson(String const& jsonText) const
    {
        HashMap<String, EncodingOptionValue> optionMap;
        try
        {
            nlohmann::json json = nlohmann::json::parse(static_cast<std::string_view>(jsonText));
            if (!json.is_object())
            {
                return makeError<HashMap<String, EncodingOptionValue>, String>("Options JSON must be an object");
            }
            for (auto& [k, v] : json.items())
            {
                String key{k.c_str()};
                auto defOpt = getDefinition(key);
                String canonical = defOpt.hasValue() ? defOpt->key : (findCanonicalKey(key).hasValue() ? findCanonicalKey(key).getValue() : key);

                if (defOpt.hasValue())
                {
                    switch (defOpt->type)
                    {
                        case EncodingOptionType::Bool:
                            if (v.is_boolean())
                            {
                                optionMap[canonical] = static_cast<bool>(v);
                            }
                            else if (v.is_string())
                            {
                                auto r = coerceStringToValue(canonical, String(v.get<std::string>().c_str()), defOpt->type);
                                if (r.isError())
                                {
                                    return makeError<HashMap<String, EncodingOptionValue>, String>(r.getError());
                                }
                                optionMap[canonical] = r.getValue();
                            }
                            else
                            {
                                return makeError<HashMap<String, EncodingOptionValue>, String>(String("Invalid boolean for ") + canonical);
                            }
                            break;
                        case EncodingOptionType::Integer:
                            if (v.is_number_integer())
                            {
                                optionMap[canonical] = static_cast<int64>(v.get<int64_t>());
                            }
                            else if (v.is_string())
                            {
                                auto r = coerceStringToValue(canonical, String(v.get<std::string>().c_str()), defOpt->type);
                                if (r.isError())
                                {
                                    return makeError<HashMap<String, EncodingOptionValue>, String>(r.getError());
                                }
                                optionMap[canonical] = r.getValue();
                            }
                            else
                            {
                                return makeError<HashMap<String, EncodingOptionValue>, String>(String("Invalid integer for ") + canonical);
                            }
                            break;
                        case EncodingOptionType::Float:
                            if (v.is_number())
                            {
                                optionMap[canonical] = static_cast<double>(v.get<double>());
                            }
                            else if (v.is_string())
                            {
                                auto r = coerceStringToValue(canonical, String(v.get<std::string>().c_str()), defOpt->type);
                                if (r.isError())
                                {
                                    return makeError<HashMap<String, EncodingOptionValue>, String>(r.getError());
                                }
                                optionMap[canonical] = r.getValue();
                            }
                            else
                            {
                                return makeError<HashMap<String, EncodingOptionValue>, String>(String("Invalid float for ") + canonical);
                            }
                            break;
                        case EncodingOptionType::String:
                            if (v.is_string())
                            {
                                optionMap[canonical] = String(v.get<std::string>().c_str());
                            }
                            else
                            {
                                optionMap[canonical] = String(v.dump().c_str());
                            }
                            break;
                    }
                }
                else
                {
                    return makeError<HashMap<String, EncodingOptionValue>, String>(String("Unknown encoding option: ") + key);
                }
            }
        }
        catch (...)
        {
            return makeError<HashMap<String, EncodingOptionValue>, String>("Invalid JSON for options");
        }

        return optionMap;
    }

    Result<bool, String> EncodingOptionRegistry::applyKeyValue(String const& key, String const& value, HashMap<String, EncodingOptionValue>& optionMap) const
    {
        auto defOpt = getDefinition(key);
        String canonical = defOpt.hasValue() ? defOpt->key : (findCanonicalKey(key).hasValue() ? findCanonicalKey(key).getValue() : key);
        Optional<EncodingOptionType> defType;
        if (!defOpt.hasValue())
        {
            return makeError<bool, String>(String("Unknown encoding option: ") + key);
        }
        defType = defOpt->type;
        auto valResult = coerceStringToValue(canonical, value, defType);
        if (valResult.isError())
        {
            return makeError<bool, String>(valResult.getError());
        }
        optionMap[canonical] = valResult.getValue();
        return true;
    }
}
