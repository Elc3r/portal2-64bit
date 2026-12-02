// Host CPU information for the standalone VPC tool on Apple Silicon.
#include "tier0/platform.h"
#include <sys/sysctl.h>
#include <string.h>

const CPUInformation& GetCPUInformation()
{
    static CPUInformation info;
    if (info.m_Size != sizeof(info))
    {
        memset(&info, 0, sizeof(info));
        info.m_Size = sizeof(info);
        // CCycleCount::Sample uses monotonic nanoseconds on this host.
        info.m_Speed = 1000000000LL;
        int logical = 1, physical = 1;
        size_t size = sizeof(int);
        sysctlbyname("hw.logicalcpu", &logical, &size, NULL, 0);
        size = sizeof(int);
        sysctlbyname("hw.physicalcpu", &physical, &size, NULL, 0);
        info.m_nLogicalProcessors = static_cast<uint8>(logical > 255 ? 255 : logical);
        info.m_nPhysicalProcessors = static_cast<uint8>(physical > 255 ? 255 : physical);
        static tchar vendor[] = _T("Apple ARM64");
        info.m_szProcessorID = vendor;
    }
    return info;
}
