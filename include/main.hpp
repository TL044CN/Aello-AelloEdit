#include <Aello/Aello.hpp>

class MyApp : public Aello::Application {
public:
    /// @brief Create the window, renderer, and layers.
    /// @note Component initialization happens in run().
    void onInit() override;

    /// @brief Update the application.
    /// @param deltaTime Time elapsed since the last update, in seconds
    void onUpdate(float deltaTime) override;

    /// @brief Shut down the application.
    void onShutdown() override;
};

AELLO_APPLICATION(MyApp)
