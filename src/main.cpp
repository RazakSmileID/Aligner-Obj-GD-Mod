#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr int TEXT_OBJECT_ID = 914;
    constexpr float OPTION_SPACING = 36.f;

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

    // baca susunan grid tombol di Edit tab (kolom & baris) dari posisi tombolnya
    std::pair<int, int> detectGrid(CCArray* items) {
        if (!items || items->count() == 0) return {0, 0};

        auto first = static_cast<CCNode*>(items->objectAtIndex(0));
        const auto firstPos = first->getPosition();

        int cols = 0;
        for (unsigned i = 0; i < items->count(); i++) {
            auto node = static_cast<CCNode*>(items->objectAtIndex(i));
            if (std::abs(node->getPositionY() - firstPos.y) < 0.5f) cols++;
            else break;
        }
        cols = std::max(cols, 1);

        unsigned perPage = items->count();
        for (unsigned i = 1; i < items->count(); i++) {
            auto node = static_cast<CCNode*>(items->objectAtIndex(i));
            if (std::abs(node->getPositionX() - firstPos.x) < 0.5f &&
                std::abs(node->getPositionY() - firstPos.y) < 0.5f) {
                perPage = i;
                break;
            }
        }

        const int rows = std::max(1, static_cast<int>((perPage + cols - 1) / cols));
        return {rows, cols};
    }
}

class $modify(ObjectAlignEditorUI, EditorUI) {
    void createMoveMenu() {
        EditorUI::createMoveMenu();

        if (!m_editButtonBar || !m_editButtonBar->m_buttonArray) return;

        // menu 3 opsi perataan (awalnya tersembunyi)
        auto menu = CCMenu::create();
        menu->setID("align-menu"_spr);
        menu->setVisible(false);

        const AlignMode modes[3] = {AlignMode::Left, AlignMode::Center, AlignMode::Right};
        for (int i = 0; i < 3; i++) {
            auto spr = CircleButtonSprite::create(
                makeIcon(modes[i]), CircleBaseColor::Gray, CircleBaseSize::Small
            );
            spr->setScale(0.8f);

            auto btn = CCMenuItemSpriteExtra::create(
                spr, this, menu_selector(ObjectAlignEditorUI::onAlign)
            );
            btn->setTag(i);
            btn->setPosition({i * OPTION_SPACING + 16.f, 0.f});
            menu->addChild(btn);
        }
        this->addChild(menu, 100);

        // tombol "Obj Aligner" di Edit tab
        auto label = CCLabelBMFont::create("Obj\nAligner", "bigFont.fnt");
        label->setAlignment(kCCTextAlignmentCenter);
        label->setScale(0.24f);

        auto sprite = EditorButtonSprite::create(
            label, EditorBaseColor::Green, EditorBaseSize::Normal
        );
        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(ObjectAlignEditorUI::onToggleAlignMenu)
        );
        button->setID("align-button"_spr);

        auto items = m_editButtonBar->m_buttonArray;
        const auto [rows, cols] = detectGrid(items);

        // taruh tepat di bawah tombol pertama (Edit Extras) = satu baris ke bawah
        const unsigned index = std::min<unsigned>(cols > 0 ? cols : items->count(), items->count());
        items->insertObject(button, index);

        if (rows > 0 && cols > 0) {
            m_editButtonBar->reloadItems(rows, cols);
        }
    }

    void showUI(bool show) {
        EditorUI::showUI(show);
        if (!show) {
            if (auto menu = this->getChildByID("align-menu"_spr)) {
                menu->setVisible(false);
            }
        }
    }

    void onToggleAlignMenu(CCObject* sender) {
        auto menu = this->getChildByID("align-menu"_spr);
        if (!menu) return;

        if (menu->isVisible()) {
            menu->setVisible(false);
            return;
        }

        // munculkan opsi di sebelah kiri tombol (kalau tidak muat, di sebelah kanan)
        auto node = static_cast<CCNode*>(sender);
        const auto world = node->getParent()->convertToWorldSpace(node->getPosition());
        const auto local = this->convertToNodeSpace(world);

        float x = local.x - 3 * OPTION_SPACING - 24.f;
        if (x < 10.f) x = local.x + 30.f;

        menu->setPosition({x, local.y});
        menu->setVisible(true);
    }

    void onAlign(CCObject* sender) {
        if (auto menu = this->getChildByID("align-menu"_spr)) {
            menu->setVisible(false);
        }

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

        // simpan state untuk undo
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
