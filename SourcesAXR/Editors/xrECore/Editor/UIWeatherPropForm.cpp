// Roman-n/HybridXRay e9e52c53, xrECore/Editor/UIWeatherPropForm.cpp
#include "../../LevelEditor/Editor/UI_LevelMain.h"
#include "../../LevelEditor/Editor/UI_LevelTools.h"
#include "../../LevelEditor/Scene/Scene.h"
#include "../../LevelEditor/Editor/Tools/Light/ESceneLightTools.h"
#include "UIWeatherPropForm.h"
#include "EditorPreferences.h"
#include "../../../xrEngine/device.h"
#include "../../../xrEngine/defines.h"
#pragma push_macro("DLL_API")
#undef DLL_API
#define DLL_API
#include "../../../xrEngine/EngineAPI.h"
#pragma pop_macro("DLL_API")
#include "../../../xrSound/Sound.h"
#include "../../../xrEngine/IGame_Persistent.h"
#include "../../../xrEngine/Environment.h"
#include "../../../Include/xrRender/EnvironmentRender.h"

UIWeatherPropForm*     UIWeatherPropForm::Form = nullptr;

UIWeatherPropForm::UIWeatherPropForm()
{
    m_weather_properties = LoadEditorTexture(xrUIManager::GetDevice(), "ed\\bar\\WeatherProp");
    m_speed_time         = g_pGamePersistent->Environment().fTimeFactor;
}

UIWeatherPropForm::~UIWeatherPropForm() {}

void UIWeatherPropForm::Restore()
{
    if (!UI || !g_pGamePersistent)
        return;
    auto& Env = g_pGamePersistent->Environment();
    Env.fTimeFactor = EPrefs->env_speed;
    if (!UI->ViewFlags.is(rsEnvironment))
        return;
    const auto& Name = EPrefs->sWeather;
    if (!Name.size() || Env.WeatherCycles.find(Name) == Env.WeatherCycles.end())
    {
        Msg("! No matching level weather cycle: %s", Name.size() ? Name.c_str() : "(empty)");
        UI->ViewFlags.set(rsEnvironment, FALSE);
        return;
    }
    Env.SetWeather(Name, true);
}

void UIWeatherPropForm::Close()
{
    xr_delete(Form);
}

void UIWeatherPropForm::DrawCycleList()
{
    if (!UI || !g_pGamePersistent)
        return;
    auto& Env = g_pGamePersistent->Environment();
    const bool Enabled = UI->ViewFlags.test(rsEnvironment);
    if (ImGui::MenuItem("None", nullptr, !Enabled))
    {
        UI->ViewFlags.set(rsEnvironment, false);
        Env.Invalidate();
        UI->RedrawScene();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

    ImGui::Separator();
    for (const auto& Cycle : Env.WeatherCycles)
    {
        if (ImGui::MenuItem(Cycle.first.c_str(), nullptr, Enabled && Cycle.first == Env.CurrentCycleName))
        {
            UI->ViewFlags.set(rsEnvironment, true);
            Env.SetWeather(Cycle.first, true);
            EPrefs->sWeather = Env.CurrentCycleName;
            UI->RedrawScene();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
}

void UIWeatherPropForm::Draw()
{
    // Light and rain settings may also change through scene tools or preferences.
    if (!g_pGamePersistent || !LUI)
        return;
    auto Lights = static_cast<ESceneLightTool*>(LUI->Scene.GetTool(OBJCLASS_LIGHT));
    if (!Lights)
        return;
    m_sun_visible = Lights->m_Flags.is(ESceneLightTool::flShowSun);
    m_use_sun_dir = Lights->m_Flags.is(ESceneLightTool::flWthrSunDir);
    m_use_hemi = Lights->m_Flags.is(ESceneLightTool::flWthrHemi);
    m_raindrop_collision = EPrefs->RainCollision;
    m_snd_on_roof = EPrefs->RainOnRoof;
    auto& env = g_pGamePersistent->Environment();
    float time = env.GetGameTime();
    float time_factor = env.fTimeFactor;
    ImVec2 sizeImage   = ImVec2(369.0f, 175.0f);   // Размер изображения, которое мы хотим сделать видимым
    ImVec2 sizeButton  = ImVec2(100.0f, 22.0f);    // Размер кнопки, которое мы хотим сделать видимым
    // --------------------------------------------------------------------------------------------
    // Картинка
    {
        ImGui::SameLine(0, 0);
        ImGui::Image(m_weather_properties.Get(), ImVec2(sizeImage));
    }
    // --------------------------------------------------------------------------------------------
    ImGui::BeginChild("Center", ImVec2(370, 450), true);
    // --------------------------------------------------------------------------------------------
    // Установки времени погоды
    {
        LPCSTR titleTime = "Time settings"_RU >> u8"Установки времени";
        ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ImGui::CalcTextSize(titleTime).x) / 2);
        ImGui::TextColored(ImVec4(0, 1, 1, 0.7), titleTime);
        // --------------------------------------------------------------------------------------------
        if (ImGui::CollapsingHeader("Environment time", ImGuiTreeNodeFlags_DefaultOpen))
        {
            const u32 Seconds = u32(iFloor(time)) % (24 * 60 * 60);
            const u32 hours = Seconds / 3600, minutes = Seconds / 60 % 60, seconds = Seconds % 60;

            string128 temp;
            xr_sprintf(temp, sizeof(temp), "Current time: %02d:%02d:%02d###environment_time", hours, minutes, seconds);

            if (ImGui::SliderFloat(temp, &time, 0, DAY_LENGTH, ""))
            {
                env.Invalidate();
                if (!env.m_paused)
                    env.SetGameTime(time, time_factor);
                float current_weight;
                if (env.CurrentWeather && !env.CurrentWeather->empty())
                    env.lerp(current_weight);
            }
            if (ImGui::DragFloat("Time factor", &time_factor, 1.f, 1.f, 10000.f))
            {
                if (!env.m_paused)
                    env.SetGameTime(time, time_factor);
                m_speed_time = time_factor;
            }
            // --------------------------------------------------------------------------------------------
            ImGui::Separator();
            ImGui::Spacing();
            // --------------------------------------------------------------------------------------------
            {
                ImGui::BeginGroup();
                ImGui::SameLine(0, 3);
                if (ImGui::InputFloat("Speed"_RU >> u8"Скорость", &m_speed_time, 1.f, 10.f, "%.1f"))
                    clamp(m_speed_time, 0.f, 10000.f);
                ImGui::EndGroup();
            }
        }
    }
    // --------------------------------------------------------------------------------------------
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    // --------------------------------------------------------------------------------------------
    // Выбор погодного цикла
    const bool Enabled = UI->ViewFlags.test(rsEnvironment);
    {
        LPCSTR titleWeatherCycle = "Weather cycle selection"_RU >> u8"Выбор погодного цикла";
        ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ImGui::CalcTextSize(titleWeatherCycle).x) / 2);
        ImGui::TextColored(ImVec4(0, 1, 1, 0.7), titleWeatherCycle);
        // --------------------------------------------------------------------------------------------
        if (ImGui::BeginCombo("Weather cycle"_RU >> u8"Погодный цикл", Enabled ? env.CurrentCycleName.c_str() : "None"))
        {
            DrawCycleList();
            ImGui::EndCombo();
        }
    }
    // --------------------------------------------------------------------------------------------
    ImGui::Separator();
    // --------------------------------------------------------------------------------------------
    // Освещение
    {
        LPCSTR titleLightingSettings = "Lighting settings in the Editor"_RU >> u8"Настройки освещения в редакторе";
        ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ImGui::CalcTextSize(titleLightingSettings).x) / 2);
        ImGui::TextColored(ImVec4(0, 1, 1, 0.7), titleLightingSettings);
        ImGui::Spacing();
        ImGui::SameLine(10, 0);
        // --------------------------------------------------------------------------------------------
        // Освещение Сцены
        {
            bool lighting = UI->ViewFlags.test(rsLighting);
            if (ImGui::Checkbox("Lighting"_RU >> u8"Освещение Сцены", &lighting))
            {
                UI->ViewFlags.set(rsLighting, lighting);
                UI->RedrawScene();
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Turn off/on the general light of the entire scene. Turning off this light may be necessary\n to use the settings below to make the scene lighting closer to the game view."_RU >> u8"Выкл/вкл общего света всей сцены. Выключение этого света может потребоваться,\n чтоб с помощью настроек ниже сделать освещение сцены приближённое к игровому виду.");
            }
        }
        // --------------------------------------------------------------------------------------------
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::SameLine(10, 0);
        // --------------------------------------------------------------------------------------------
        // Отображение солнца
        {
            if (ImGui::Checkbox("Sun Visible"_RU >> u8"Отображение солнца", &m_sun_visible))
            {
                IsShowSunChanged();
                UI->RedrawScene();
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Turn Off/on showing the sun."_RU >> u8"Выкл/вкл отображение солнца.");
            }
        }
        // --------------------------------------------------------------------------------------------
        ImGui::Spacing();
        ImGui::SameLine(10, 0);
        // --------------------------------------------------------------------------------------------
        // Использовать погодное движение солнца
        {
            if (ImGui::Checkbox("Use Sun Dir"_RU >> u8"Погодное движение солнца", &m_use_sun_dir))
            {
                IsUseSunDirChanged();
                UI->RedrawScene();
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Turn Off/on using the weather movement of the sun.\n If enabled, solar illumination will correspond to the position of the sun in weather cycles,\n otherwise the sun will be static and correspond to the position set in the global settings."_RU >>
                u8"Выкл/вкл использование погодного движения солнца.\n Если включить, то освещение солнцем будет сооответствовать положению солнца в погодных циклах,\n в ином случае солнце будет статично и соответствовать положению выставленному в глобальных настройках.");
            }
        }
        // --------------------------------------------------------------------------------------------
        ImGui::Spacing();
        ImGui::SameLine(10, 0);
        // --------------------------------------------------------------------------------------------
        // Использовать Hemi
        {
            if (ImGui::Checkbox("Use Hemi"_RU >> u8"Использовать Hemi", &m_use_hemi))
            {
                IsUseHemiChanged();
                UI->RedrawScene();
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Turn Off/on using Hemi lighting."_RU >> u8"Выкл/вкл использование Hemi освещения.");
            }
        }
    }
    // --------------------------------------------------------------------------------------------
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    // --------------------------------------------------------------------------------------------
    // Прочие настройки
    LPCSTR titleOther = "Other settings"_RU >> u8"Прочие настройки";
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ImGui::CalcTextSize(titleOther).x) / 2);
    ImGui::TextColored(ImVec4(0, 1, 1, 0.7), titleOther);
    // --------------------------------------------------------------------------------------------
    ImGui::Spacing();
    ImGui::SameLine(10, 0);
    // --------------------------------------------------------------------------------------------
    // Коллизия дождя
    {
        if (ImGui::Checkbox("Collision of raindrops"_RU >> u8"Коллизия капель дождя", &m_raindrop_collision))
        {
            IsRaindropCollisionChanged();
            UI->RedrawScene();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Turn On/Off Collision of raindrops."_RU >> u8"Вкл/выкл Коллизию капель дождя.");
        }
    }
    // --------------------------------------------------------------------------------------------
    ImGui::Spacing();
    ImGui::SameLine(10, 0);
    // --------------------------------------------------------------------------------------------
    // Звук дождя по крыше
    {
        if (ImGui::Checkbox("Sound of rain on roof"_RU >> u8"Звук дождя по крыше", &m_snd_on_roof))
        {
            IsSndOnRoofChanged();
            Reload();
            UI->RedrawScene();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Turn On/Off sound of rain on roof."_RU >> u8"Вкл/выкл Звук дождя по крыше.");
        }
    }
    // --------------------------------------------------------------------------------------------
    ImGui::Spacing();
    ImGui::SameLine(10, 0);
    // --------------------------------------------------------------------------------------------
    // Туман
    {
        bool UseFog = UI->ViewFlags.test(rsFog);
        if (ImGui::Checkbox("Fog"_RU >> u8"Туман", &UseFog))
        {
            UI->ViewFlags.set(rsFog, UseFog);
            UI->RedrawScene();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Turn On/Off fog in the scene."_RU >> u8"Вкл/выкл туман в сцене.");
        }
    }
    // --------------------------------------------------------------------------------------------
    ImGui::Spacing();
    ImGui::SameLine(10, 0);
    // --------------------------------------------------------------------------------------------
    // В реальном времени
    {
        bool RealTime = UI->ViewFlags.test(rsRenderRealTime);
        if (ImGui::Checkbox("Real Time"_RU >> u8"В реальном времени", &RealTime))
        {
            UI->ViewFlags.set(rsRenderRealTime, RealTime);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    // --------------------------------------------------------------------------------------------
    ImGui::Spacing();
    ImGui::SameLine(10, 0);
    // --------------------------------------------------------------------------------------------
    // Отключить звуки
    {
        bool MuteSounds = UI->ViewFlags.test(rsMuteSounds);
        if (ImGui::Checkbox("Mute Sounds"_RU >> u8"Отключить звуки", &MuteSounds))
        {
            UI->ViewFlags.set(rsMuteSounds, MuteSounds);
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Disable all sounds in the editor."_RU >> u8"Отключить все звуки в редакторе.");
        }
    }
    // --------------------------------------------------------------------------------------------
    ImGui::Spacing();
    ImGui::SameLine(10, 0);
    // --------------------------------------------------------------------------------------------
    // Статистика
    {
        bool sStats = UI->ViewFlags.test(rsStatistic);
        if (ImGui::Checkbox("Stats"_RU >> u8"Статистика", &sStats))
        {
            UI->ViewFlags.set(rsStatistic, sStats);
            UI->RedrawScene();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("Enable statistics display."_RU >> u8"Включить отображение статистики.");
        }
    }
    // --------------------------------------------------------------------------------------------
    ImGui::Spacing();
    ImGui::SameLine(10, 0);
    // --------------------------------------------------------------------------------------------
    // Показать Сетку
    {
        bool DrawGrid = UI->ViewFlags.test(rsDrawGrid);
        if (ImGui::Checkbox("Draw Grid"_RU >> u8"Показать сетку", &DrawGrid))
        {
            UI->ViewFlags.set(rsDrawGrid, DrawGrid);
            UI->RedrawScene();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    // --------------------------------------------------------------------------------------------
    ImGui::Spacing();
    ImGui::EndChild();
    ImGui::Spacing();
    // --------------------------------------------------------------------------------------------
    // Кнопка "Закрыть"
    {
        ImGui::SetCursorPosX((ImGui::GetWindowWidth() - sizeButton.x - (sizeButton.x + 3)) / 2);
        if (ImGui::Button("Apply"_RU >> u8"Применить", sizeButton))
        {
            if (!env.m_paused)
                env.SetGameTime(time, m_speed_time);
            EPrefs->env_speed = m_speed_time;
            UI->RedrawScene();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    // --------------------------------------------------------------------------------------------
    ImGui::SameLine();
    // --------------------------------------------------------------------------------------------
    // Кнопка "Закрыть"
    {
        ImGui::SetCursorPosX((ImGui::GetWindowWidth() - sizeButton.x + (sizeButton.x + 3)) / 2);
        if (ImGui::Button("Close"_RU >> u8"Закрыть", sizeButton))
        {
            UI->RedrawScene();
            bOpen = false;
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    // --------------------------------------------------------------------------------------------
    ImGui::Spacing();
}

void UIWeatherPropForm::Update()
{
    if (!Form || TUI::ActiveWorkspace != TUI::Level)
        return;

    if (!Form->IsClosed())
    {
        ImGui::SetNextWindowPos(ImGui::GetWindowViewport()->GetCenter(), ImGuiCond_Appearing, { 0.5f, 0.5f });
        if (ImGui::Begin("Weather Properties"_RU >> u8"Свойства погоды", nullptr, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize/* | ImGuiWindowFlags_NoBackground*/))
        {
            Form->Draw();
        }
        ImGui::End();
    }
    else
    {
        xr_delete(Form);
    }
}

void UIWeatherPropForm::Show()
{
    if (!Form && g_pGamePersistent)
        Form = xr_new<UIWeatherPropForm>();
}

void UIWeatherPropForm::IsShowSunChanged() const
{
    auto Lights = static_cast<ESceneLightTool*>(LUI->Scene.GetTool(OBJCLASS_LIGHT));
    Lights->m_Flags.set(ESceneLightTool::flShowSun, m_sun_visible);
    Lights->OnLightSunChanged(nullptr);
}

void UIWeatherPropForm::IsUseSunDirChanged() const
{
    auto Lights = static_cast<ESceneLightTool*>(LUI->Scene.GetTool(OBJCLASS_LIGHT));
    Lights->m_Flags.set(ESceneLightTool::flWthrSunDir, m_use_sun_dir);
    Lights->OnLightSunChanged(nullptr);
}

void UIWeatherPropForm::IsUseHemiChanged() const
{
    auto Lights = static_cast<ESceneLightTool*>(LUI->Scene.GetTool(OBJCLASS_LIGHT));
    Lights->m_Flags.set(ESceneLightTool::flWthrHemi, m_use_hemi);
    Lights->OnLightSunChanged(nullptr);
}

void UIWeatherPropForm::IsRaindropCollisionChanged() const
{
    EPrefs->RainCollision = m_raindrop_collision;
    UI->RedrawScene();
}

void UIWeatherPropForm::IsSndOnRoofChanged() const
{
    EPrefs->RainOnRoof = m_snd_on_roof;
    UI->RedrawScene();
}


void UIWeatherPropForm::ReloadConfigs()
{
    if (!g_pGamePersistent)
        return;
    // AXR's OnAppEnd would also destroy the game HUD and end the session.
    auto& Env = g_pGamePersistent->Environment();
    Env.unload();
    Env.load();
    Restore();
}

void UIWeatherPropForm::Reload()
{
    if (!g_pGamePersistent)
        return;
    auto& Env = g_pGamePersistent->Environment();
    Env.OnDeviceDestroy();
    Env.OnDeviceCreate();
    Restore();
}

// AXR's ordinary Environment::OnFrame is gated on a running level.
// Keep the editor's cycle separate and advance it once per engine frame.
void CLevelTool::GetCurrentFog(u32& fog_color, float& s_fog, float& e_fog)
{
    if (UI->ViewFlags.is(rsEnvironment) && UI->ViewFlags.is(rsFog) && g_pGamePersistent && g_pGamePersistent->Environment().CurrentEnv)
    {
        s_fog          = g_pGamePersistent->Environment().CurrentEnv->fog_near;
        e_fog          = g_pGamePersistent->Environment().CurrentEnv->fog_far;
        Fvector& f_clr = g_pGamePersistent->Environment().CurrentEnv->fog_color;
        fog_color      = color_rgba_f(f_clr.x, f_clr.y, f_clr.z, 1.f);
    }
    else
    {
        s_fog     = UI->ViewFlags.is(rsFog) ? (1.0f - fFogness) * 0.85f * UI->ZFar() : 0.99f * UI->ZFar();
        e_fog     = UI->ViewFlags.is(rsFog) ? 0.91f * UI->ZFar() : UI->ZFar();
        fog_color = dwFogColor;
    }
}

void CLevelTool::StopWeatherRain()
{
    if (g_pGamePersistent)
        g_pGamePersistent->Environment().PreviewRain(nullptr, false, false);
}

void CLevelTool::RenderWeatherRain()
{
    const auto State = UI->GetEState();
    if (!g_pGamePersistent || (State != esEditScene && State != esEditLightAnim) ||
        !UI->ViewFlags.is(rsEnvironment) || !g_pGamePersistent->Environment().CurrentEnv)
    {
        StopWeatherRain();
        return;
    }
    g_pGamePersistent->Environment().PreviewRain([](const Fvector& Start, const Fvector& Direction, float& Range)
    {
        return LTools->Scene.RayPick(Range, Start, Direction, nullptr);
    }, !!EPrefs->RainCollision, !!EPrefs->RainOnRoof);
}

void CLevelTool::RenderEnvironment()
{
    const auto State = UI->GetEState();
    if ((State != esEditScene && State != esEditLightAnim) || (!UI->ViewFlags.is(rsEnvironment) && !UI->GamePreviewActive()) ||
        !g_pGamePersistent)
        return;
    auto& Env = g_pGamePersistent->Environment();
    if (!Env.CurrentWeather || Env.CurrentWeather->empty() || !Env.CurrentEnv)
        return;
    if (WeatherFrame != Device.dwFrame)
    {
        WeatherFrame = Device.dwFrame;
        if (!Env.m_paused && UI->ViewFlags.is(rsRenderRealTime))
        {
            const float Start = clampr(EPrefs->env_from_time, 0.f, DAY_LENGTH - 1.f);
            const float End = clampr(EPrefs->env_to_time, Start + 1.f, DAY_LENGTH);
            float Time = Env.GetGameTime() + Device.fTimeDelta * Env.fTimeFactor;
            if (Time < Start || Time >= End)
            {
                Time = Start + fmodf(_max(0.f, Time - Start), End - Start);
                Env.Invalidate();
            }
            Env.SetGameTime(Time, Env.fTimeFactor);
        }
    }
    float Weight;
    Env.lerp(Weight);
    Env.m_pRender->OnFrame(Env);
    if (UI->GamePreviewActive())
        return;
    Env.m_pRender->RenderSky(Env);
    if (!fis_zero(Env.CurrentEnv->clouds_color.w, EPS_L))
        Env.m_pRender->RenderClouds(Env);
}

