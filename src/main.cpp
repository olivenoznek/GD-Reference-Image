#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>

#include <algorithm>

using namespace geode::prelude;

class $modify(ReferenceEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) {
            return false;
        }

        auto winSize = CCDirector::get()->getWinSize();

        auto menu = CCMenu::create();
        menu->setPosition(CCPointZero);

        auto buttonSprite = ButtonSprite::create(
            "IMG",
            40,
            true,
            "goldFont.fnt",
            "GJ_button_01.png",
            25.f,
            0.7f
        );

        auto button = CCMenuItemSpriteExtra::create(
            buttonSprite,
            this,
            menu_selector(ReferenceEditorUI::onPickImage)
        );
        button->setPosition({winSize.width - 38.f, winSize.height - 42.f});

        menu->addChild(button);
        this->addChild(menu, 1000);

        return true;
    }

    void onPickImage(CCObject*) {
        file::FilePickOptions options;
        options.filters.push_back({
            "Imágenes",
            {"*.png", "*.jpg", "*.jpeg", "*.webp"}
        });

        Ref<ReferenceEditorUI> self(this);

        async::spawn(
            file::pick(file::PickMode::OpenFile, options),
            [self](file::PickResult result) {
                if (!self || !result) {
                    return;
                }

                auto selectedPath = result.unwrap();
                if (!selectedPath) {
                    return;
                }

                auto image = CCSprite::create(selectedPath->string().c_str());
                if (!image) {
                    Notification::create(
                        "No se pudo cargar la imagen",
                        NotificationIcon::Error
                    )->show();
                    return;
                }

                if (auto previous = self->getChildByID("gd-reference-image-overlay")) {
                    previous->removeFromParent();
                }

                auto winSize = CCDirector::get()->getWinSize();
                auto imageSize = image->getContentSize();

                if (imageSize.width <= 0.f || imageSize.height <= 0.f) {
                    return;
                }

                auto maxWidth = winSize.width * 0.72f;
                auto maxHeight = winSize.height * 0.72f;
                auto scale = std::min({
                    1.f,
                    maxWidth / imageSize.width,
                    maxHeight / imageSize.height
                });

                image->setID("gd-reference-image-overlay");
                image->setScale(scale);
                image->setOpacity(160);
                image->setPosition(winSize / 2.f);

                // This sprite is attached only to the editor UI, not to the
                // level's object layer, so it is never saved with the level.
                self->addChild(image, 900);
            }
        );
    }
};

$on_mod(Loaded) {
    log::info("Imagen de referencia GD cargado correctamente.");
}
