// KoToPaint — точка на вход.
#include "app/application.hpp"

int main(int /*argc*/, char** /*argv*/) {
    kotopaint::Application app;
    if (!app.init()) {
        return 1;
    }
    app.run();
    app.shutdown();
    return 0;
}
