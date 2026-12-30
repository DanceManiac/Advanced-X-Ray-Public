// Roman-n/HybridXRay e9e52c53, pDomain.cpp and ParticleEffectActionsImpl.cpp
#include "../xrECore/Editor/ui_main.h"
#include "ParticleEffectActions.h"
#include "../Public/PropertiesListHelper.h"
#include "../xrEProps/FolderLib.h"

using namespace PAPI;

xr_token2 actions_token[] =
{
    {"Avoid", "Steer particles away from a domain of space.", PAAvoidID},
    {"Bounce", "Bounce particles off a domain of space.", PABounceID},
    {"Copy VertexB", "Set the secondary position from current position.", PACopyVertexBID},
    {"Damping", "Simulate air by slowing down particle velocities.", PADampingID},
    {"Explosion", "An Explosion.", PAExplosionID},
    {"Follow", "Accelerate toward the next particle in the group.", PAFollowID},
    {"Gravitate", "Accelerate each particle toward each other particle.", PAGravitateID},
    {"Gravity", "Accelerate particles in the given direction.", PAGravityID},
    {"Jet", "Accelerate particles that are near the center of the jet.", PAJetID},
    {"Kill Old", "Remove old particles.", PAKillOldID},
    {"Match Velocity", "Modify each particle’s velocity to be similar to that of its neighbors.", PAMatchVelocityID},
    {"Move", "Move particle positions based on velocities.", PAMoveID},
    {"Orbit Line", "Accelerate toward the closest point on the given line.", PAOrbitLineID},
    {"Orbit Point", "Accelerate toward the given center point.", PAOrbitPointID},
    {"Random Accel", "Accelerate particles in random directions.", PARandomAccelID},
    {"Random Displace", "Immediately replace position with a position from the domain.", PARandomDisplaceID},
    {"Random Velocity", "Immediately replace velocity with a velocity from the domain.", PARandomVelocityID},
    {"Restore", "Over time, restore particles to their secondary positions.", PARestoreID},
    {"Scatter", "Scatter particles from center.", PAScatterID},
    {"Sink", "Kill particles with positions on wrong side of the specified domain.", PASinkID},
    {"Sink Velocity", "Kill particles with velocities on wrong side of the specified domain.", PASinkVelocityID},
    {"Source", "Add particles in the specified domain.", PASourceID},
    {"Speed Limit", "Clamp each particle’s speed to the given min and max.", PASpeedLimitID},
    {"Target Color", "Change color of all particles toward the specified color.", PATargetColorID},
    {"Target Size", "Change sizes of all particles toward the specified size.", PATargetSizeID},
    {"Target Rotate", "Change rotate of all particles toward the specified rotation.", PATargetRotateID},
    {"Target Velocity", "Change velocity of all particles toward the specified velocity.", PATargetVelocityID},
    {"Vortex", "Swirl particles around a vortex.", PAVortexID},
    {"Turbulence", "A Turbulence.", PATurbulenceID},
    {0, 0}
};
xr_token domain_token[] =
{
    { "Point", PDPoint },
    { "Line", PDLine },
    { "Triangle", PDTriangle },
    { "Plane", PDPlane },
    { "Box", PDBox },
    { "Sphere", PDSphere },
    { "Cylinder", PDCylinder },
    { "Cone", PDCone },
    { "Blob", PDBlob },
    { "Disc", PDDisc },
    { "Rectangle", PDRectangle },
    { 0, 0 }
};

void     PDomain::OnTypeChange(PropValue* sender)
{
    ExecCommand(COMMAND_UPDATE_PROPERTIES);
}


void PDomain::FillProp(PropItemVec& items, LPCSTR pref, u32 clr)
{
    PropValue* V;
    V = PHelper().CreateToken32(items, pref, (u32*)&type, domain_token);
    V->OnChangeEvent.bind(this, &PDomain::OnTypeChange);
    V->Owner()->prop_color = clr;

    switch (e_type)
    {
        case vNum:
            switch (type)
            {
                case PDPoint:
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Center"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDLine:
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Point 1"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Point 2"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDTriangle:
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Vertex 1"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Vertex 2"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Vertex 3"), &v[2], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDPlane:
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Origin"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Normal"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDBox:
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Min"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Max"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDSphere:
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Center"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Inner"), &f[3], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[4], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDCylinder:
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Point 1"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Point 2"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Inner"), &f[6], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[7], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDCone:
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Apex"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "End Point"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Inner"), &f[6], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[7], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDBlob:
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Center"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[3], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDDisc:
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Center"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Normal"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Inner"), &f[6], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[7], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDRectangle:
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Origin"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Basis U"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Basis V"), &v[2], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                default:
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Translate"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Rotate"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVector(items, PrepareKey(pref, "Scale"), &v[2], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
            }
            break;
        case vAngle:
            switch (type)
            {
                case PDPoint:
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Center"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDLine:
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Point 1"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Point 2"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDTriangle:
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Vertex 1"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Vertex 2"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Vertex 3"), &v[2], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDPlane:
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Origin"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Normal"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDBox:
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Min"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Max"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDSphere:
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Center"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Inner"), &f[3], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[4], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDCylinder:
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Point 1"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Point 2"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Inner"), &f[6], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[7], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDCone:
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Apex"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "End Point"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Inner"), &f[6], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[7], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDBlob:
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Center"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[3], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDDisc:
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Center"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Normal"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Inner"), &f[6], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[7], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                case PDRectangle:
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Origin"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Basis U"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Basis V"), &v[2], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
                default:
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Translate"), &v[0], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Rotate"), &v[1], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateAngle3(items, PrepareKey(pref, "Scale"), &v[2], flt_min, flt_max, 0.001f, 3);
                    V->Owner()->prop_color = clr;
                    break;
            }
            break;
        case vColor:
            switch (type)
            {
                case PDPoint:
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Center"), &v[0]);
                    V->Owner()->prop_color = clr;
                    break;
                case PDLine:
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Point 1"), &v[0]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Point 2"), &v[1]);
                    V->Owner()->prop_color = clr;
                    break;
                case PDTriangle:
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Vertex 1"), &v[0]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Vertex 2"), &v[1]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Vertex 3"), &v[2]);
                    V->Owner()->prop_color = clr;
                    break;
                case PDPlane:
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Origin"), &v[0]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Normal"), &v[1]);
                    V->Owner()->prop_color = clr;
                    break;
                case PDBox:
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Min"), &v[0]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Max"), &v[1]);
                    V->Owner()->prop_color = clr;
                    break;
                case PDSphere:
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Center"), &v[0]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Inner"), &f[3]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[4]);
                    V->Owner()->prop_color = clr;
                    break;
                case PDCylinder:
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Point 1"), &v[0]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Point 2"), &v[1]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Inner"), &f[6]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[7]);
                    V->Owner()->prop_color = clr;
                    break;
                case PDCone:
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Apex"), &v[0]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "End Point"), &v[1]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Inner"), &f[6]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[7]);
                    V->Owner()->prop_color = clr;
                    break;
                case PDBlob:
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Center"), &v[0]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[3]);
                    V->Owner()->prop_color = clr;
                    break;
                case PDDisc:
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Center"), &v[0]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Normal"), &v[1]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Inner"), &f[6]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateFloat(items, PrepareKey(pref, "Radius Outer"), &f[7]);
                    V->Owner()->prop_color = clr;
                    break;
                case PDRectangle:
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Origin"), &v[0]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Basis U"), &v[1]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Basis V"), &v[2]);
                    V->Owner()->prop_color = clr;
                    break;
                default:
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Translate"), &v[0]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Rotate"), &v[1]);
                    V->Owner()->prop_color = clr;
                    V                      = PHelper().CreateVColor(items, PrepareKey(pref, "Scale"), &v[2]);
                    V->Owner()->prop_color = clr;
                    break;
            }
            break;
    }
}

void EParticleAction::FillProp(PropItemVec& items, LPCSTR pref, u32 clr)
{
    PropValue* V = 0;
    for (OrderVecIt o_it = orders.begin(); o_it != orders.end(); o_it++)
    {
        LPCSTR name = o_it->name.c_str();
        V = nullptr;
        switch (o_it->type)
        {
            case tpDomain:
                domains[o_it->name].FillProp(items, PrepareKey(pref, name).c_str(), clr);
                break;
            case tpVector:
            {
                PVector& vect = vectors[o_it->name];
                switch (vect.type)
                {
                    case PVector::vNum:
                        V = PHelper().CreateVector(items, PrepareKey(pref, name).c_str(), &vect.val, vect.mn, vect.mx, 0.001f, 3);
                        break;
                    case PVector::vAngle:
                        V = PHelper().CreateAngle3(items, PrepareKey(pref, name).c_str(), &vect.val, vect.mn, vect.mx, 0.001f, 3);
                        break;
                    case PVector::vColor:
                        V = PHelper().CreateVColor(items, PrepareKey(pref, name).c_str(), &vect.val);
                        break;
                }
            }
            break;
            case tpFloat:
            {
                PFloat& flt = floats[o_it->name];
                V           = PHelper().CreateFloat(items, PrepareKey(pref, name).c_str(), &flt.val, flt.mn, flt.mx, 0.001f, 3);
            }
            break;
            case tpInt:
            {
                PInt& el = ints[o_it->name];
                V        = PHelper().CreateS32(items, PrepareKey(pref, name).c_str(), &el.val, el.mn, el.mx);
            }
            break;
            case tpBool:
                V = PHelper().CreateBOOL(items, PrepareKey(pref, name).c_str(), &bools[o_it->name].val);
                break;
        }
        if (V)
            V->Owner()->prop_color = clr;
    }
    V                      = PHelper().CreateFlag32(items, PrepareKey(pref, "Draw").c_str(), &flags, flDraw);
    V->Owner()->prop_color = clr;
    V                      = PHelper().CreateFlag32(items, PrepareKey(pref, "Enabled").c_str(), &flags, flEnabled);
    V->Owner()->prop_color = clr;
}

