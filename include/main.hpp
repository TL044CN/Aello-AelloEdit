#include <Aello/Aello.hpp>

class MyApp : public Aello::Application {
public:
    /// @brief Initializes the application
    /// @details This function is called when the application is initialized.
    /// @note This function is used to create the correct Window, Renderer and Layers.
    ///       The respective initialization for each component will be done in run()!
    void onInit() override;

    /// @brief Updates the application
    /// @param deltaTime The time elapsed since the last update
    void onUpdate(float deltaTime) override;

    /// @brief Shuts down the application
    void onShutdown() override;
};

AELLO_APPLICATION(MyApp)
