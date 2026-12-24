#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>

#include <algorithm>

using namespace geode::prelude;

// Pantalla fija: el nodo se añade a la escena raíz, no a EditorUI ni a la cámara.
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
        if (!CCNode::init() || !image) return false;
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

    bool isTouchOverMenu(CCNode* scene, char const* menuID, CCPoint worldPoint) {
        auto menu = scene ? scene->getChildByID(menuID) : nullptr;
        if (!menu || !menu->isVisible()) return false;

        auto localPoint = menu->convertToNodeSpace(worldPoint);
        auto children = menu->getChildren();
        for (unsigned int i = 0; children && i < children->count(); ++i) {
            auto child = static_cast<CCNode*>(children->objectAtIndex(i));
            if (child && child->isVisible() &&
                child->boundingBox().containsPoint(localPoint)) {
                return true;
            }
        }
        return false;
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!m_moveEnabled || !m_image || !m_image->isVisible()) return false;

        auto scene = CCDirector::get()->getRunningScene();
        auto worldPoint = touch->getLocation();
        if (isTouchOverMenu(scene, "gd-reference-controls-menu", worldPoint)) {
            return false;
        }

        auto point = this->convertToNodeSpace(worldPoint);
        if (!m_image->boundingBox().containsPoint(point)) return false;
        m_dragging = true;
        m_lastPoint = point;
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_dragging || !m_image) return;
        auto point = this->convertToNodeSpace(touch->getLocation());
        m_image->setPosition(m_image->getPosition() + (point - m_lastPoint));
        m_lastPoint = point;
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override { m_dragging = false; }
    void ccTouchCancelled(CCTouch*, CCEvent*) override { m_dragging = false; }
    CCSprite* getImage() const { return m_image; }

private:
    CCSprite* m_image = nullptr;
    CCPoint m_lastPoint = CCPointZero;
    bool m_dragging = false;
    bool m_moveEnabled = false;
};

class $modify(ReferenceEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        // Añadir IMG al menú nativo que usa el editor para sus botones.
        auto editorButtons = this->getChildByID("editor-buttons-menu");
        if (!editorButtons) {
            log::error("GD Reference Image: no se encontró editor-buttons-menu");
            return true;
        }

        auto mainSprite = ButtonSprite::create(
            "IMG", 40, true, "goldFont.fnt", "GJ_button_01.png", 25.f, 0.7f
        );
        auto mainButton = CCMenuItemSpriteExtra::create(
            mainSprite, this, menu_selector(ReferenceEditorUI::onToggleControls)
        );
        mainButton->setID("gd-reference-main-button");
        editorButtons->addChild(mainButton);
        editorButtons->updateLayout();
        m_fields->m_mainButton = mainButton;

        auto winSize = CCDirector::get()->getWinSize();
        auto controlsMenu = CCMenu::create();
        controlsMenu->setPosition(CCPointZero);
        controlsMenu->setID("gd-reference-controls-menu");
        auto startX = winSize.width * 0.12f;
        auto rowY = winSize.height * 0.78f - 58.f;
        auto colGap = 92.f;
        auto rowGap = 48.f;

        this->addControl(controlsMenu, "AÑADIR", {startX, rowY},
                         menu_selector(ReferenceEditorUI::onPickImage));
        this->addControl(controlsMenu, "Z+", {startX + colGap, rowY},
                         menu_selector(ReferenceEditorUI::onZoomIn));
        this->addControl(controlsMenu, "Z-", {startX + colGap * 2.f, rowY},
                         menu_selector(ReferenceEditorUI::onZoomOut));
        this->addControl(controlsMenu, "O+", {startX + colGap * 3.f, rowY},
                         menu_selector(ReferenceEditorUI::onOpacityUp));
        this->addControl(controlsMenu, "O-", {startX, rowY - rowGap},
                         menu_selector(ReferenceEditorUI::onOpacityDown));
        this->addControl(controlsMenu, "MOVER", {startX + colGap, rowY - rowGap},
                         menu_selector(ReferenceEditorUI::onToggleMove));
        this->addControl(controlsMenu, "X", {startX + colGap * 2.f, rowY - rowGap},
                         menu_selector(ReferenceEditorUI::onRemoveImage));

        controlsMenu->setVisible(false);
        this->addChild(controlsMenu, 1000);
        m_fields->m_controlsMenu = controlsMenu;
        return true;
    }

    void showUI(bool isActive) {
        EditorUI::showUI(isActive);
        if (m_fields->m_mainButton)
            m_fields->m_mainButton->setVisible(isActive);
        if (m_fields->m_controlsMenu)
            m_fields->m_controlsMenu->setVisible(isActive && m_fields->m_controlsOpen);
    }

    void addControl(CCMenu* menu, char const* label, CCPoint position,
                    SEL_MenuHandler callback) {
        auto sprite = ButtonSprite::create(
            label, 30, true, "goldFont.fnt", "GJ_button_01.png", 22.f, 0.52f
        );
        auto item = CCMenuItemSpriteExtra::create(sprite, this, callback);
        item->setPosition(position);
        menu->addChild(item);
        if (std::string(label) == "MOVER") {
            m_fields->m_moveButtonSprite = sprite;
            sprite->setColor(ccc3(170, 170, 170));
        }
    }

    CCNode* getOverlayRoot() {
        return CCDirector::get()->getRunningScene();
    }

    ReferenceImageLayer* getReferenceLayer() {
        auto root = this->getOverlayRoot();
        return root ? typeinfo_cast<ReferenceImageLayer*>(
            root->getChildByID("gd-reference-image-overlay")
        ) : nullptr;
    }

    void onToggleControls(CCObject*) {
        m_fields->m_controlsOpen = !m_fields->m_controlsOpen;
        if (m_fields->m_controlsMenu)
            m_fields->m_controlsMenu->setVisible(m_fields->m_controlsOpen);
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
            if (auto image = layer->getImage())
                image->setScale(std::min(image->getScale() * 1.15f, 5.f));
        }
    }

    void onZoomOut(CCObject*) {
        if (auto layer = this->getReferenceLayer()) {
            if (auto image = layer->getImage())
                image->setScale(std::max(image->getScale() / 1.15f, 0.05f));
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
        if (auto layer = this->getReferenceLayer()) layer->removeFromParent();
        m_fields->m_moveMode = false;
        if (m_fields->m_moveButtonSprite)
            m_fields->m_moveButtonSprite->setColor(ccc3(170, 170, 170));
    }

    void onPickImage(CCObject*) {
        file::FilePickOptions options;
        options.filters.push_back({"Imágenes", {"*.png", "*.jpg", "*.jpeg", "*.webp"}});
        Ref<ReferenceEditorUI> self(this);

        async::spawn(
            file::pick(file::PickMode::OpenFile, options),
            [self](file::PickResult result) {
                if (!self || !result) return;
                auto selectedPath = result.unwrap();
                if (!selectedPath) return;

                auto image = CCSprite::create(selectedPath->string().c_str());
                if (!image) {
                    Notification::create("No se pudo cargar la imagen",
                                         NotificationIcon::Error)->show();
                    return;
                }

                auto root = self->getOverlayRoot();
                if (!root) return;
                if (auto previous = root->getChildByID("gd-reference-image-overlay"))
                    previous->removeFromParent();

                auto winSize = CCDirector::get()->getWinSize();
                auto imageSize = image->getContentSize();
                if (imageSize.width <= 0.f || imageSize.height <= 0.f) return;

                auto scale = std::min({
                    1.f,
                    (winSize.width * 0.72f) / imageSize.width,
                    (winSize.height * 0.72f) / imageSize.height
                });
                image->setScale(scale);
                image->setOpacity(220);
                image->setPosition(winSize / 2.f);

                auto layer = ReferenceImageLayer::create(image);
                if (!layer) return;
                layer->setMoveEnabled(self->m_fields->m_moveMode);
                layer->setID("gd-reference-image-overlay");
                // La referencia queda detrás de la interfaz del editor.
                root->addChild(layer, 0);
            }
        );
    }

public:
    struct Fields {
        bool m_moveMode = false;
        ButtonSprite* m_moveButtonSprite = nullptr;
        CCMenuItemSpriteExtra* m_mainButton = nullptr;
        CCMenu* m_controlsMenu = nullptr;
        bool m_controlsOpen = false;
    };
};

$on_mod(Loaded) {
    log::info("Imagen de referencia GD cargado correctamente.");
}
