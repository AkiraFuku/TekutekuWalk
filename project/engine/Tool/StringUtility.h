#pragma once
#include <string>

namespace F9Engine {

namespace StringUtility
{
    std::wstring ConvertString(const std::string& str);
    std::string ConvertString(const std::wstring& str);
};

} // namespace F9Engine
