// Round-trip both editor records and the xrLC wire format, without disk I/O.
#include "../LevelEditor/Scene/SceneCompilerErrors.h"
#include <sstream>

bool CheckCompilerErrors()
{
    CToolCustom::SDebugDraw Source, Loaded;
    std::istringstream Nodes("Vertex 7 [1.25][2][-3]\nNode 4\n[7][3][2]\nVertex invalid\n");
    if (!LoadXrAICompilerError(Nodes, Source) || Source.m_Points.size() != 2)
        return false;
    Fvector A, B, C;
    A.set(1.25f, 2.f, -3.f);
    B.set(7.f, 3.f, 2.f);
    C.set(9.f, 8.f, 7.f);
    Source.AppendLine(A, B, 0xff010203, false, true);
    Source.AppendWireFace(A, B, C);
    CMemoryWriter Errors;
    SaveCompilerError(Errors, Source);
    IReader Input(Errors.pointer(), Errors.size());
    if (!LoadCompilerError(Input, Loaded) || Loaded.m_Points.size() != 2 ||
        Loaded.m_Lines.size() != 1 || Loaded.m_WireFaces.size() != 1 ||
        !Loaded.m_Points[0].p[0].similar(A) || !Loaded.m_Points[1].p[0].similar(B) ||
        Loaded.m_Points[0].descr != "single linked node" || Loaded.m_Points[1].descr != "cannot be reached to the node" ||
        Loaded.m_Lines.front().c != 0xff010203 || Loaded.m_Lines.front().i ||
        !Loaded.m_WireFaces.front().p[2].similar(C))
        return false;
    IReader Cut(Errors.pointer(), Errors.size() - 1);
    if (LoadCompilerError(Cut, Loaded) || Loaded.m_Points.size() != 2)
        return false;
    CMemoryWriter Legacy;
    Legacy.open_chunk(0);
    Legacy.w_u32(1);
    Legacy.w_fvector3(B);
    Legacy.close_chunk();
    Legacy.open_chunk(2);
    Legacy.w_u32(1);
    Legacy.w_fvector3(A);
    Legacy.w_fvector3(B);
    Legacy.w_fvector3(C);
    Legacy.close_chunk();
    IReader Old(Legacy.pointer(), Legacy.size());
    if (!LoadCompilerError(Old, Loaded) || Loaded.m_Points.size() != 1 ||
        Loaded.m_Points.front().descr != "TJ" || !Loaded.m_Points.front().p[0].similar(B) ||
        Loaded.m_WireFaces.size() != 1 || !Loaded.m_Lines.empty())
        return false;
    printf("SDK xrLC/xrAI: point, line, face, descriptions, legacy and truncated chunks PASS\n");
    return true;
}
