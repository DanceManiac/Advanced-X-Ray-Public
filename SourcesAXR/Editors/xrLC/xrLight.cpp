#include "stdafx.h"
#include <random>
#include "build.h"

#include "../xrLCLight/xrdeflector.h"
#include "../xrLCLight/xrThread.h"
#include "../xrLCLight/xrLC_GlobalData.h"
#include "../xrLCLight/xrLightVertex.h"

#include "../../xrcore/xrSyncronize.h"
// #include "../xrLCLight/net_task_manager.h"
#include "../xrLCLight/mu_model_light.h"
xrCriticalSection task_CS
#ifdef PROFILE_CRITICAL_SECTIONS
    (MUTEX_PROFILE_ID(task_C_S))
#endif   // PROFILE_CRITICAL_SECTIONS
        ;

xr_vector<int> task_pool;

class CLMThread: public CThread
{
private:
    HASH          H;
    CDB::COLLIDER DB;
    base_lighting LightsSelected;

public:
    CLMThread(u32 ID): CThread(ID)
    {
        // thMonitor= TRUE;
        thMessages = FALSE;
    }

    virtual void Execute()
    {
        CDeflector* D = 0;

        for (;;)
        {
            // Get task
            task_CS.Enter();
            thProgress = 1.f - float(task_pool.size()) / float(lc_global_data()->g_deflectors().size());
            if (task_pool.empty())
            {
                task_CS.Leave();
                return;
            }

            D = lc_global_data()->g_deflectors()[task_pool.back()];
            task_pool.pop_back();
            task_CS.Leave();

            // Perform operation
            try
            {
                D->Light(&DB, &LightsSelected, H);
            }
            catch (...)
            {
                clMsg("* ERROR: CLMThread::Execute - light");
            }
        }
    }
};

void CBuild::LMapsLocal()
{

    mem_Compact();

    // Randomize deflectors
#ifndef NET_CMP
    std::shuffle(lc_global_data()->g_deflectors().begin(), lc_global_data()->g_deflectors().end(), std::mt19937{});
#endif

#ifndef NET_CMP
    for (u32 dit = 0; dit < lc_global_data()->g_deflectors().size(); dit++)
        task_pool.push_back(dit);
#else
    task_pool.push_back(14);
    task_pool.push_back(16);
#endif

    // Main process (4 threads)
    Status("Lighting...");
    CThreadManager threads;
    const u32      thNUM = 6;
    CTimer         start_time;
    start_time.Start();
    for (int L = 0; L < thNUM; L++)
        threads.start(xr_new<CLMThread>(L));
    threads.wait(500);
    clMsg("%f seconds", start_time.GetElapsed_sec());
}

void CBuild::LMaps()
{
    //****************************************** Lmaps
    Phase("LIGHT: LMaps...");
    // DeflectorsStats ();
    LMapsLocal();
}
void                CBuild::Light()
{
    //****************************************** Implicit
    {
        Phase("LIGHT: Implicit...");
        mem_Compact();
        ImplicitLighting();
    }

    LMaps();

    //****************************************** Vertex
    Phase("LIGHT: Vertex...");
    mem_Compact();

    LightVertex();

    //

    WaitMuModelsLocalCalcLightening();
    //	get_task_manager().wait_all();
    //
    //****************************************** Merge LMAPS
    {
        Phase("LIGHT: Merging lightmaps...");
        mem_Compact();

        xrPhase_MergeLM();
    }
}

void CBuild::LightVertex()
{
    ::LightVertex(!!g_build_options.b_net_light);
}
