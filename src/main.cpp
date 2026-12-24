#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>

#include <algorithm>

using namespace geode::prelude;

// The image stays outside the level's object data. Touches are captured only
// when move mode is enabled and the user touches the image itself.
class ReferenceImageLayer : public CCNode, public CCTouchDelegate {
public:
    static ReferenceImageLayer* create(CCSprite* image) {
        auto ret = new ReferenceImageLayer();
        if (ret && ret->initWithImage(image)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    bool initWithImage(CCSprite* image) {
        if (!CCNode::init() || !image) {
            return false;
        }

        m_image = image;
        m_image->setID("gd-reference-image-sprite");
        this->addChild(m_image);
        return true;
    }

    void onEnter() override {
        CCNode::onEnter();
        CCTouchDispatcher::get()->addTargetedDelegate(this, 0, true);
    }

    void onExit() override {
        CCTouchDispatcher::get()->removeDelegate(this);
        CCNode::onExit();
    }

    void setMoveEnabled(bool enabled) {
        m_moveEnabled = enabled;
        m_dragging = false;
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!m_moveEnabled || !m_image || !m_image->isVisible()) {
            return false;
        }

        auto point = this->convertToNodeSpace(touch->getLocation());
        if (!m_image->boundingBox().containsPoint(point)) {
            return false;
        }

        m_dragging = true;
        m_lastPoint = point;
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_dragging || !m_image) {
            return;
        }

        auto point = this->convertToNodeSpace(touch->getLocation());
        auto delta = point - m_lastPoint;
        m_image->setPosition(m_image->getPosition() + delta);
        m_lastPoint = point;
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        m_dragging = false;
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override {
        m_dragging = false;
    }

    CCSprite* getImage() const {
        return m_image;
    }

private:
    CCSprite* m_image = nullptr;
    CCPoint m_lastPoint = CCPointZero;
    bool m_dragging = false;
    bool m_moveEnabled = false;
};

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

        auto controlsY = winSize.height - 105.f;
        auto controlsStartX = winSize.width * 0.50f - 130.f;
        this->addControl(menu, "Z+", {controlsStartX, controlsY},
                         menu_selector(ReferenceEditorUI::onZoomIn));
        this->addControl(menu, "Z-", {controlsStartX + 52.f, controlsY},
                         menu_selector(ReferenceEditorUI::onZoomOut));
        this->addControl(menu, "O+", {controlsStartX + 104.f, controlsY},
                         menu_selector(ReferenceEditorUI::onOpacityUp));
        this->addControl(menu, "O-", {controlsStartX + 156.f, controlsY},
                         menu_selector(ReferenceEditorUI::onOpacityDown));
        this->addControl(menu, "X", {controlsStartX + 208.f, controlsY},
                         menu_selector(ReferenceEditorUI::onRemoveImage));

        m_fields->m_moveButtonSprite = ButtonSprite::create(
            "MOVER", 30, true, "goldFont.fnt", "GJ_button_01.png", 22.f, 0.62f
        );
        m_fields->m_moveButtonSprite->setColor(ccc3(170, 170, 170));
        auto moveButton = CCMenuItemSpriteExtra::create(
            m_fields->m_moveButtonSprite,
            this,
            menu_selector(ReferenceEditorUI::onToggleMove)
        );
        moveButton->setPosition({controlsStartX + 260.f, controlsY});
        menu->addChild(moveButton);

        this->addChild(menu, 10000);
        return true;
    }

    void addControl(CCMenu* menu, char const* label, CCPoint position,
                    SEL_MenuHandler callback) {
        auto sprite = ButtonSprite::create(
            label, 30, true, "goldFont.fnt", "GJ_button_01.png", 22.f, 0.62f
        );
        auto item = CCMenuItemSpriteExtra::create(sprite, this, callback);
        item->setPosition(position);
        menu->addChild(item);
    }

    ReferenceImageLayer* getReferenceLayer() {
        return typeinfo_cast<ReferenceImageLayer*>(
            this->getChildByID("gd-reference-image-overlay")
        );
    }

    void onToggleMove(CCObject*) {
        m_fields->m_moveMode = !m_fields->m_moveMode;
        if (auto layer = this->getReferenceLayer()) {
            layer->setMoveEnabled(m_fields->m_moveMode);
        }
        if (m_fields->m_moveButtonSprite) {
            m_fields->m_moveButtonSprite->setColor(
                m_fields->m_moveMode ? ccc3(90, 235, 110) : ccc3(170, 170, 170)
            );
        }
        Notification::create(
            m_fields->m_moveMode ? "Mover activado" : "Mover desactivado",
            NotificationIcon::Info
        )->show();
    }

    void onZoomIn(CCObject*) {
        if (auto layer = this->getReferenceLayer()) {
            if (auto image = layer->getImage()) {
                image->setScale(std::min(image->getScale() * 1.15f, 5.f));
            }
        }
    }

    void onZoomOut(CCObject*) {
        if (auto layer = this->getReferenceLayer()) {
            if (auto image = layer->getImage()) {
                image->setScale(std::max(image->getScale() / 1.15f, 0.05f));
            }
        }
    }

    void onOpacityUp(CCObject*) {
        if (auto layer = this->getReferenceLayer()) {
            if (auto image = layer->getImage()) {
                image->setOpacity(static_cast<GLubyte>(
                    std::min(255, static_cast<int>(image->getOpacity()) + 20)
                ));
            }
        }
    }

    void onOpacityDown(CCObject*) {
        if (auto layer = this->getReferenceLayer()) {
            if (auto image = layer->getImage()) {
                image->setOpacity(static_cast<GLubyte>(
                    std::max(25, static_cast<int>(image->getOpacity()) - 20)
                ));
            }
        }
    }

    void onRemoveImage(CCObject*) {
        if (auto layer = this->getReferenceLayer()) {
            layer->removeFromParent();
        }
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

                auto scale = std::min({
                    1.f,
                    (winSize.width * 0.72f) / imageSize.width,
                    (winSize.height * 0.72f) / imageSize.height
                });

                image->setScale(scale);
                image->setOpacity(220);
                image->setPosition(winSize / 2.f);

                auto layer = ReferenceImageLayer::create(image);
                if (!layer) {
                    return;
                }

                layer->setMoveEnabled(self->m_fields->m_moveMode);
                layer->setID("gd-reference-image-overlay");
                self->addChild(layer, 900);
            }
        );
    }

public:
    struct Fields {
        bool m_moveMode = false;
        ButtonSprite* m_moveButtonSprite = nullptr;
    };
};

$on_mod(Loaded) {
    log::info("Imagen de referencia GD cargado correctamente.");
}
