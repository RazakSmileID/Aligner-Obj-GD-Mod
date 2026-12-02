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
        icon->setAnchorPoint({0.5f, 0.5f}); // CCNode bawaan beranchor (0,0), bikin ikon geser ke kanan-atas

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

class $modify(ObjectAlignEditorUI, EditorUI) {
    struct Fields {
        CCMenuItemSpriteExtra* m_alignButton = nullptr;
        CCPoint m_alignOffset = {0.f, 0.f};   // posisi tombol relatif terhadap tombol Copy
        float m_copyBaseScale = 1.f;
        EditorButtonSprite* m_alignSprite = nullptr;
        bool m_alignEnabled = true;
        float m_lastAlignScale = -1.f;
    };

    bool init(LevelEditorLayer* lel) {
        if (!EditorUI::init(lel)) return false;
        this->setupAlignUI();
        return true;
    }

    void setupAlignUI() {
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

        // tombol "Obj Aligner": posisinya satu kolom di kiri tombol Copy dan
        // sebaris dengan Edit Special, yaitu tepat di bawah tombol Edit Extras.
        // Tombol ini sengaja TIDAK dimasukkan ke grid tombol Edit (supaya tidak
        // mengacaukan tata letak bawaan GD), tapi ditaruh di EditorUI dan
        // posisinya diikutkan ke tombol Copy tiap frame.
        if (!m_copyBtn || !m_pasteBtn || !m_editSpecialBtn) return;
        if (!m_copyBtn->getParent()) return;

        const float pitchX = m_pasteBtn->getPositionX() - m_copyBtn->getPositionX();
        const CCPoint pos = {
            m_copyBtn->getPositionX() - pitchX,
            m_editSpecialBtn->getPositionY()
        };

        auto label = CCLabelBMFont::create("Obj\nAligner", "bigFont.fnt");
        label->setAlignment(kCCTextAlignmentCenter);
        label->setScale(0.24f);

        auto sprite = EditorButtonSprite::create(
            label, EditorBaseColor::Green, EditorBaseSize::Normal
        );

        // samakan ukuran dengan tombol bawaan
        const float target = m_copyBtn->getScaledContentSize().width;
        if (target > 0.f && sprite->getContentSize().width > 0.f) {
            sprite->setScale(target / sprite->getContentSize().width);
        }

        // supaya warna/transparansi berlaku ke seluruh isi tombol (termasuk teks)
        sprite->setCascadeColorEnabled(true);
        sprite->setCascadeOpacityEnabled(true);

        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(ObjectAlignEditorUI::onToggleAlignMenu)
        );
        button->setID("align-button"_spr);

        auto buttonMenu = CCMenu::create();
        buttonMenu->setPosition({0.f, 0.f});
        buttonMenu->addChild(button);
        this->addChild(buttonMenu, 100);

        m_fields->m_alignButton = button;
        m_fields->m_alignSprite = sprite;
        m_fields->m_alignOffset = pos - m_copyBtn->getPosition();
        m_fields->m_copyBaseScale = m_copyBtn->getScale();

        this->schedule(schedule_selector(ObjectAlignEditorUI::syncAlignButton));
        this->syncAlignButton(0.f);
    }

    // tombol Obj Aligner ikut tampil, hilang, bergeser, dan mengecil bersama tombol Copy
    // (saat playtest, ganti tab, atau animasi sembunyi/tampil UI editor)
    void syncAlignButton(float) {
        auto button = m_fields->m_alignButton;
        if (!button || !m_copyBtn) return;

        auto parent = m_copyBtn->getParent();

        bool visible = parent != nullptr;
        for (CCNode* node = m_copyBtn; node && visible; node = node->getParent()) {
            if (!node->isVisible()) visible = false;
        }
        button->setVisible(visible);

        if (!visible) {
            if (auto menu = this->getChildByID("align-menu"_spr)) {
                menu->setVisible(false);
            }
            return;
        }

        // ikut redup seperti tombol Copy (Copy redup saat tidak ada objek yang dipilih)
        const bool enabled = m_copyBtn->isEnabled();
        if (enabled != m_fields->m_alignEnabled) {
            m_fields->m_alignEnabled = enabled;
            button->setEnabled(enabled);
            if (auto spr = m_fields->m_alignSprite) {
                spr->setColor(enabled ? ccColor3B{255, 255, 255} : ccColor3B{110, 110, 110});
                spr->setOpacity(enabled ? 255 : 150);
            }
        }
        if (!enabled) {
            if (auto menu = this->getChildByID("align-menu"_spr)) {
                menu->setVisible(false);
            }
        }

        // hanya ikut MENGECIL (animasi muncul/hilang). Saat Copy ditekan, tombol Copy
        // membesar sebentar; itu sengaja tidak diikuti.
        const float base = m_fields->m_copyBaseScale;
        const float rawRatio = base > 0.f ? m_copyBtn->getScale() / base : 1.f;
        const float ratio = std::min(1.f, rawRatio);

        // posisi target (di ruang tombol Copy) -> ruang EditorUI
        const CCPoint targetInParent = m_copyBtn->getPosition() + m_fields->m_alignOffset * ratio;
        button->setPosition(this->convertToNodeSpace(parent->convertToWorldSpace(targetInParent)));

        // skala ruang tombol Copy -> ruang EditorUI
        const CCPoint p0 = this->convertToNodeSpace(parent->convertToWorldSpace({0.f, 0.f}));
        const CCPoint p1 = this->convertToNodeSpace(parent->convertToWorldSpace({1.f, 0.f}));
        const float unit = p1.x - p0.x;
        const float newScale = ratio * (unit > 0.f ? unit : 1.f);
        // jangan timpa animasi tekan milik tombol ini kalau skalanya tidak berubah
        if (std::abs(newScale - m_fields->m_lastAlignScale) > 0.001f) {
            m_fields->m_lastAlignScale = newScale;
            button->setScale(newScale);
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
