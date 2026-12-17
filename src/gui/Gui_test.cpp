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
#include <brisk/gui/WidgetTree.hpp>

#include "Catch2Utils.hpp"

using namespace Brisk;

TEST_CASE("Widget constructors") {}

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
