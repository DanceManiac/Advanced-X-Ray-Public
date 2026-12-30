// Roman-n/HybridXRay e9e52c53, xrLC and xrDO_Light cl_log.cpp, embedded mode only.
#include "../xrLCLight/xrLC_Light.h"
#include "cl_log.h"
#include <atomic>

static std::atomic<int> LastStep{-1};

void Phase(LPCSTR Name)
{
    LastStep.store(-1);
    Msg("* %s", Name);
}

void Progress(float Value)
{
    if (Value < 0.f || Value > 1.f)
        return;
    const int Step = int(Value * 10.f);
    int Previous = LastStep.load();
    if (Step > Previous && LastStep.compare_exchange_strong(Previous, Step))
        Msg("    | %d%%", Step * 10);
}

void Status(const char* Format, ...)
{
    va_list Args;
    va_start(Args, Format);
    char Line[1024];
    _vsnprintf_s(Line, _TRUNCATE, Format, Args);
    va_end(Args);
    Msg("    | %s", Line);
}

void clMsg(const char* Format, ...)
{
    va_list Args;
    va_start(Args, Format);
    char Line[1024];
    _vsnprintf_s(Line, _TRUNCATE, Format, Args);
    va_end(Args);
    Msg("    |    | %s", Line);
}

class client_log_impl: public i_lc_log
{
    virtual void clMsg(LPCSTR msg)
    {
        ::clMsg("%s", msg);
    }
    virtual void clLog(LPCSTR msg)
    {
        Log(msg);
    }
    virtual void Status(LPCSTR msg)
    {
        ::Status("%s", msg);
    }
    virtual void Progress(const float F)
    {
        ::Progress(F);
    }
    virtual void Phase(LPCSTR phase_name)
    {
        ::Phase(phase_name);
    }

public:
    client_log_impl()
    {
        lc_log = this;
    }
} client_log_impl;
