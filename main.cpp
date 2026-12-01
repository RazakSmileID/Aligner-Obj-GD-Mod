#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr int TEXT_OBJECT_ID = 914;

    enum class AlignMode {
        Left = 0,
        Center = 1,
        Right = 2
    };

    // lebar objek di editor (untuk objek teks: lebar labelnya)
    float objectWidth(GameObject* obj) {
        if (obj->m_objectID == TEXT_OBJECT_ID) {
            if (auto label = obj->getChildByType<CCLabelBMFont>(0)) {
                return label->getContentSize().width * label->getScale() * std::abs(obj->getScaleX());
            }
        }
        return obj->getObjectRect().size.width;
    }

    // ikon dibuat dari 3 garis, tanpa file gambar
    CCNode* makeIcon(AlignMode mode) {
        constexpr float fullWidth = 22.f;
        const float widths[3] = {22.f, 14.f, 18.f};

        auto icon = CCNode::create();
        icon->setContentSize({fullWidth, 17.f});

        for (int i = 0; i < 3; i++) {
            const float w = widths[i];
            float x = 0.f;
            if (mode == AlignMode::Center) x = (fullWidth - w) / 2.f;
            if (mode == AlignMode::Right) x = fullWidth - w;

            auto bar = CCLayerColor::create({255, 255, 255, 255}, w, 3.f);
            bar->setPosition({x, 14.f - i * 7.f});
            icon->addChild(bar);
        }
        return icon;
    }
}

class $modify(TextAlignEditorUI, EditorUI) {
    bool init(LevelEditorLayer* lel) {
        if (!EditorUI::init(lel)) return false;

        const float x = static_cast<float>(Mod::get()->getSettingValue<int64_t>("button-x"));
        const float y = static_cast<float>(Mod::get()->getSettingValue<int64_t>("button-y"));

        auto menu = CCMenu::create();
        menu->setID("align-menu"_spr);
        menu->setPosition({x, y});

        const AlignMode modes[3] = {AlignMode::Left, AlignMode::Center, AlignMode::Right};
        for (int i = 0; i < 3; i++) {
            auto spr = CircleButtonSprite::create(
                makeIcon(modes[i]), CircleBaseColor::Gray, CircleBaseSize::Small
            );
            spr->setScale(0.8f);

            auto btn = CCMenuItemSpriteExtra::create(
                spr, this, menu_selector(TextAlignEditorUI::onAlign)
            );
            btn->setTag(i);
            btn->setPosition({0.f, -i * 32.f});
            menu->addChild(btn);
        }

        this->addChild(menu, 100);
        return true;
    }

    void showUI(bool show) {
        EditorUI::showUI(show);
        if (auto menu = this->getChildByID("align-menu"_spr)) {
            menu->setVisible(show);
        }
    }

    void onAlign(CCObject* sender) {
        const auto mode = static_cast<AlignMode>(sender->getTag());
        const bool allowAll = Mod::get()->getSettingValue<bool>("allow-all-objects");

        std::vector<GameObject*> targets;
        for (auto obj : CCArrayExt<GameObject*>(this->getSelectedObjects())) {
            if (allowAll || obj->m_objectID == TEXT_OBJECT_ID) {
                targets.push_back(obj);
            }
        }

        if (targets.size() < 2) {
            Notification::create(
                allowAll ? "Select at least 2 objects" : "Select at least 2 text objects",
                NotificationIcon::Warning
            )->show();
            return;
        }

        float minLeft = std::numeric_limits<float>::max();
        float maxRight = std::numeric_limits<float>::lowest();
        for (auto obj : targets) {
            const float half = objectWidth(obj) / 2.f;
            const float px = obj->getPositionX();
            minLeft = std::min(minLeft, px - half);
            maxRight = std::max(maxRight, px + half);
        }
        const float center = (minLeft + maxRight) / 2.f;

        // simpan state untuk undo (Ctrl+Z / tombol undo)
        this->createUndoObject(UndoCommand::Transform, false);

        for (auto obj : targets) {
            const float half = objectWidth(obj) / 2.f;
            const float px = obj->getPositionX();

            float delta = 0.f;
            switch (mode) {
                case AlignMode::Left:   delta = minLeft - (px - half); break;
                case AlignMode::Center: delta = center - px; break;
                case AlignMode::Right:  delta = maxRight - (px + half); break;
            }

            if (std::abs(delta) > 0.001f) {
                this->moveObject(obj, ccp(delta, 0.f));
            }
        }
    }
};
