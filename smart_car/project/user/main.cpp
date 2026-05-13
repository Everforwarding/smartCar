#include "vofa_camera_stream.hpp"
#include "display_manager.hpp"

int main()
{
    DisplayManager display_mgr;
    DisplayManager::Config disp_cfg;

    if (display_mgr.init(disp_cfg) < 0)
        return -1;

    display_mgr.start_display_thread();

    VofaCameraStream app;
    VofaCameraStream::Config cfg;

    if (app.init(cfg) < 0)
        return -1;

    app.run_forever();

    display_mgr.stop_display_thread();
    return 0;
}
