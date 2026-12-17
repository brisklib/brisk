/*
 * Brisk
 *
 * Cross-platform application framework
 * --------------------------------------------------------------
 *
 * Copyright (C) 2025 Brisk Developers
 *
 * This file is part of the Brisk library.
 *
 * Brisk is dual-licensed under the GNU General Public License, version 2 (GPL-2.0+),
 * and a commercial license. You may use, modify, and distribute this software under
 * the terms of the GPL-2.0+ license if you comply with its conditions.
 *
 * You should have received a copy of the GNU General Public License along with this program.
 * If not, see <http://www.gnu.org/licenses/>.
 *
 * If you do not wish to be bound by the GPL-2.0+ license, you must purchase a commercial
 * license. For commercial licensing options, please visit: https://brisklib.com
 */
#include <catch2/catch_all.hpp>

#include <brisk/gui/Gui.hpp>
#include <brisk/gui/GuiWindow.hpp>
#include <brisk/gui/WidgetTree.hpp>

#include "Catch2Utils.hpp"

using namespace Brisk;

namespace {
class WheelWidget : public Widget {
public:
    int horizontal = 0;
    int vertical   = 0;

    void onEvent(Event& event) override {
        if (event.as<EventMouseXWheel>()) {
            ++horizontal;
            event.stopPropagation();
        } else if (event.as<EventMouseYWheel>()) {
            ++vertical;
            event.stopPropagation();
        }
    }
};

class TestGuiWindow : public GuiWindow {
public:
    TestGuiWindow() : GuiWindow(nullptr) {}
    using GuiWindow::onWheelEvent;
    using GuiWindow::m_inputQueue;
};
} // namespace

TEST_CASE("Widget constructors") {}

TEST_CASE("Wheel events dispatch both axes") {
    TestGuiWindow window;
    auto widget = rcnew WheelWidget{};
    window.tree().setRoot(widget);
    window.m_inputQueue.hitTest.add(widget, InputShape{ Rectangle{ -10, -10, 10, 10 } }, false, 0);

    CHECK(window.onWheelEvent(1.f, 0.f));
    CHECK(widget->horizontal == 1);
    CHECK(window.onWheelEvent(1.f, 1.f));
    CHECK(widget->horizontal == 2);
    CHECK(widget->vertical == 1);
    CHECK_FALSE(window.onWheelEvent(0.f, 0.f));
}

TEST_CASE("Focused paint bounds include the frame despite an offset shadow") {
    class TestWidget : public Widget {
    public:
        using Widget::setRect;
    };
    InputQueue queue;
    WidgetTree tree{ &queue };
    auto root = rcnew Widget{};
    auto plain = rcnew TestWidget{};
    auto shadowed = rcnew TestWidget{};
    root->append(plain);
    root->append(shadowed);
    tree.setViewportRectangle({ 0, 0, 200, 200 });
    tree.setRoot(root);
    plain->tabStop = true;
    shadowed->tabStop = true;
    plain->setRect({ 40, 40, 80, 80 });
    shadowed->setRect({ 40, 40, 80, 80 });
    shadowed->shadowOffset = { 20.f, 0.f };
    queue.setFocus(plain, true);
    const Rectangle frameBounds = plain->adjustedRect();
    queue.setFocus(shadowed, true);
    CHECK(shadowed->adjustedRect().intersection(frameBounds) == frameBounds);
}

TEST_CASE("Focused paint bounds cover the scaled focus stroke") {
    class TestWidget : public Widget {
    public:
        using Widget::setRect;
    };
    const float savedPixelRatio = pixelRatio();
    pixelRatio() = 4.f;
    InputQueue queue;
    WidgetTree tree{ &queue };
    auto widget = rcnew TestWidget{};
    widget->tabStop = true;
    tree.setViewportRectangle({ 0, 0, 200, 200 });
    tree.setRoot(widget);
    widget->setRect({ 40, 40, 80, 80 });
    queue.setFocus(widget, true);
    const Rectangle strokeBounds{ 35, 35, 85, 85 };
    CHECK(widget->adjustedRect().intersection(strokeBounds) == strokeBounds);
    pixelRatio() = savedPixelRatio;
}

TEST_CASE("Tab traversal continues from a disabled focused widget") {
    InputQueue queue;
    WidgetTree tree{ &queue };
    auto root = rcnew Widget{};
    auto a    = rcnew Widget{};
    auto b    = rcnew Widget{};
    auto c    = rcnew Widget{};
    a->tabStop = true;
    b->tabStop = true;
    c->tabStop = true;
    root->append(a);
    root->append(b);
    root->append(c);
    tree.setViewportRectangle(Rectangle{ 0, 0, 400, 400 });
    tree.setRoot(root);
    REQUIRE(queue.tabList.size() == 3);

    queue.setFocus(b, true);
    b->enabled = false;
    REQUIRE(queue.processEvent(EventKeyPressed{ { { {}, KeyModifiers::None }, KeyCode::Tab }, false }));
    CHECK(queue.focused.lock() == c);

    queue.setFocus(b, true);
    REQUIRE(queue.processEvent(EventKeyPressed{ { { {}, KeyModifiers::Shift }, KeyCode::Tab }, false }));
    CHECK(queue.focused.lock() == a);

    a->enabled = false;
    c->enabled = false;
    queue.setFocus(b, true);
    REQUIRE(queue.processEvent(EventKeyPressed{ { { {}, KeyModifiers::None }, KeyCode::Tab }, false }));
    CHECK(queue.focused.lock() == b);
}

TEST_CASE("Replacing a widget detaches the old subtree") {
    WidgetTree tree;
    auto root        = rcnew Widget{};
    auto oldChild    = rcnew Widget{};
    auto descendant  = rcnew Widget{};
    auto replacement = rcnew Widget{};
    oldChild->append(descendant);
    root->append(oldChild);
    tree.setRoot(root);

    REQUIRE(root->replace(oldChild, replacement, false));
    CHECK(oldChild->parent() == nullptr);
    CHECK(oldChild->tree() == nullptr);
    CHECK(descendant->parent() == oldChild.get());
    CHECK(descendant->tree() == nullptr);
    CHECK(replacement->parent() == root.get());
    CHECK(replacement->tree() == &tree);

    REQUIRE(root->replace(replacement, replacement, false));
    CHECK(replacement->parent() == root.get());
    CHECK(replacement->tree() == &tree);
}
