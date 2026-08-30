/**
 * @file main.cpp
 * @author Shodan
 * @brief AelloEdit application entry point
 * @version 0.1
 * @date 2026-08-23
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "main.hpp"

#include "AelloEdit/ChromeLayer.hpp"
#include "AelloEdit/SceneViewportLayer.hpp"

#include <Aello/Platform/GLFW/GLFWWindow.hpp>
#include <Aello/Platform/Vulkan/VulkanRenderer.hpp>
#include <Aello_GUI/Core/ImGuiLayer.hpp>
#include <Aello_GUI/Debug/AssetPreviewLayer.hpp>

#include <GLFW/glfw3.h>

#include <filesystem>
#include <vector>

void MyApp::onInit() {
    mName = "AelloEdit";
    mSize = {1280, 720};

    mWindow = std::make_unique<Aello::GLFWWindow>(Aello::GLFWWindow::Hints{{GLFW_CLIENT_API, GLFW_NO_API}});

    const auto& [width, height] = mSize;
    mWindow->init(width, height, mName);

    auto& renderer =
        createRenderer<Aello::VulkanRenderer>(getWindow<Aello::GLFWWindow>(), Aello::PresentModePreference::VSync);
    renderer.setClearColor(glm::vec4(0.02f, 0.02f, 0.02f, 1.0f));

    auto sceneViewport = std::make_unique<Aello::Edit::SceneViewportLayer>(1280, 720, *mResourceManager);
    auto& sceneViewportRef = *sceneViewport;
    pushLayer(std::move(sceneViewport), Aello::LayerPurpose::Game);

    auto materialPreview = std::make_unique<Aello::GUI::AssetPreviewLayer>(320, 320, *mResourceManager);
    auto& materialPreviewRef = *materialPreview;
    pushLayer(std::move(materialPreview), Aello::LayerPurpose::Game);

    auto browserPreview = std::make_unique<Aello::GUI::AssetPreviewLayer>(256, 256, *mResourceManager);
    auto& browserPreviewRef = *browserPreview;
    pushLayer(std::move(browserPreview), Aello::LayerPurpose::Game);

    // Constructed (not pushed) here, ahead of ChromeLayer, purely so ChromeLayer
    // can hold a live reference for its own viewport gizmo labels - it must
    // still be *pushed* last (see ImGuiLayer's own doc comment on why), which
    // this preserves below.
    auto imguiLayer =
        std::make_unique<Aello::GUI::ImGuiLayer>(*mWindow, std::vector<std::filesystem::path>{"fonts/DejaVuSans.ttf"});
    auto& imguiLayerRef = *imguiLayer;

    pushLayer(std::make_unique<Aello::Edit::ChromeLayer>(*mResourceManager, renderer, sceneViewportRef,
                                                         materialPreviewRef, browserPreviewRef, imguiLayerRef),
              Aello::LayerPurpose::Overlay);
    pushLayer(std::move(imguiLayer), Aello::LayerPurpose::Overlay);
}

void MyApp::onUpdate(float /*deltaTime*/) {}

void MyApp::onShutdown() {}
