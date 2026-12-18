#include "gallery_window.hpp"

class GalleryApp final : public jewel::Application {
    void onStart() override {
        window_ = jewel::Ref<gallery::GalleryWindow>(new gallery::GalleryWindow());
        window_->show();
    }

    jewel::Ref<gallery::GalleryWindow> window_;
};

int main(int argc, char* argv[]) {
    return jewel::Application::run<GalleryApp>(argc, argv);
}
