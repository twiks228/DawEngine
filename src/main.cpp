#include <cctype>
#include <cstdio>
#include <string>

#include <GLFW/glfw3.h>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include "audio_engine.hpp"
#include "ui_widgets.hpp"
#include "ui_panels.hpp"

static AudioEngine* g_pAudioEngine = nullptr;

static void GlfwDropCallback(GLFWwindow* window, int count, const char** paths)
{
    (void)window;
    if (!g_pAudioEngine || count <= 0 || !paths)
        return;

    for (int i = 0; i < count; ++i)
    {
        if (!paths[i])
            continue;

        std::string p = paths[i];
        if (p.size() < 4)
            continue;

        std::string ext;
        for (size_t k = p.size() - 4; k < p.size(); ++k)
            ext.push_back((char)std::tolower((unsigned char)p[k]));

        if (ext == ".wav")
            g_pAudioEngine->LoadWavToNewTrack(p);
    }
}

int main(int, char**)
{
    glfwSetErrorCallback([](int code, const char* desc) {
        std::fprintf(stderr, "GLFW error %d: %s\n", code, desc ? desc : "");
        });

    if (!glfwInit())
        return 1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    GLFWwindow* window = glfwCreateWindow(
        1440, 900,
        "DawEngine Pro - Studio Multitrack & Stem Player (FL / Ableton Hybrid)",
        nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    StudioUI::ApplyStudioTheme(0);

    AudioEngine engine;
    engine.Initialize();
    g_pAudioEngine = &engine;
    glfwSetDropCallback(window, GlfwDropCallback);

    StudioWorkspaceState st;
    bool dockBuilt = false;

    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // ------------------------------------------------------- DOCKSPACE
        ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::SetNextWindowViewport(vp->ID);

        const ImGuiWindowFlags rootFlags =
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoDocking;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

        ImGui::Begin("StudioDockSpaceRoot", nullptr, rootFlags);
        ImGui::PopStyleVar(3);

        const ImGuiID dockspaceId = ImGui::GetID("StudioDockSpace");

        if (!dockBuilt)
        {
            dockBuilt = true;

            ImGui::DockBuilderRemoveNode(dockspaceId);
            ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
            ImGui::DockBuilderSetNodeSize(dockspaceId, vp->WorkSize);

            ImGuiID centerId = dockspaceId;
            const ImGuiID topId = ImGui::DockBuilderSplitNode(centerId, ImGuiDir_Up, 0.055f, nullptr, &centerId);
            const ImGuiID leftId = ImGui::DockBuilderSplitNode(centerId, ImGuiDir_Left, 0.180f, nullptr, &centerId);
            const ImGuiID rightId = ImGui::DockBuilderSplitNode(centerId, ImGuiDir_Right, 0.240f, nullptr, &centerId);
            const ImGuiID bottomId = ImGui::DockBuilderSplitNode(centerId, ImGuiDir_Down, 0.380f, nullptr, &centerId);

            ImGui::DockBuilderDockWindow("Toolbar", topId);
            ImGui::DockBuilderDockWindow("Studio Browser", leftId);
            ImGui::DockBuilderDockWindow("Channel Inspector & FX", rightId);
            ImGui::DockBuilderDockWindow("Console & Instruments", bottomId);
            ImGui::DockBuilderDockWindow("Arrangement Playlist", centerId);

            ImGui::DockBuilderFinish(dockspaceId);
        }

        ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);
        ImGui::End();

        // ----------------------------------------------------------- PANELS
        ImGui::Begin("Toolbar", nullptr,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        StudioUI::DrawTopToolbar(engine, st);
        ImGui::End();

        ImGui::Begin("Studio Browser", nullptr);
        StudioUI::DrawLeftBrowserPanel(engine, st);
        ImGui::End();

        ImGui::Begin("Channel Inspector & FX", nullptr);
        StudioUI::DrawRightInspectorRack(engine, st);
        ImGui::End();

        ImGui::Begin("Console & Instruments", nullptr);
        StudioUI::DrawBottomDockedTabs(engine, st);
        ImGui::End();

        ImGui::Begin("Arrangement Playlist", nullptr,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        StudioUI::DrawPlaylistTimeline(engine, st);
        ImGui::End();

        // ----------------------------------------------------------- HOTKEY
        if (ImGui::IsKeyPressed(ImGuiKey_Space, false) && !ImGui::GetIO().WantTextInput)
            engine.TogglePlayPause();

        ImGui::Render();

        int displayW = 0, displayH = 0;
        glfwGetFramebufferSize(window, &displayW, &displayH);
        glViewport(0, 0, displayW, displayH);
        glClearColor(0.07f, 0.08f, 0.09f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    engine.Shutdown();
    g_pAudioEngine = nullptr;

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}