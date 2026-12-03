#include "Logger.h"
#include <Windows.h>

namespace F9Engine {

namespace Logger
{
    void Logger::Log(const std::string& message){
            OutputDebugStringA(message.c_str());

    }


}

} // namespace F9Engine
