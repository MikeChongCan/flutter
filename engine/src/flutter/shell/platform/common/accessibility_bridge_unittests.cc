// Copyright 2013 The Flutter Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "accessibility_bridge.h"

#include <algorithm>

#include "gmock/gmock.h"
#include "gtest/gtest.h"

#include "flutter/third_party/accessibility/ax/ax_action_data.h"
#include "flutter/third_party/accessibility/ax/ax_tree_manager_map.h"
#include "test_accessibility_bridge.h"

namespace flutter {
namespace testing {

using ::testing::Contains;

FlutterSemanticsFlags kEmptyFlags = FlutterSemanticsFlags{};

FlutterSemanticsNode2 CreateSemanticsNode(
    int32_t id,
    const char* label,
    const std::vector<int32_t>* children = nullptr) {
  return {
      .id = id,
      // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
      .flags__deprecated__ = static_cast<FlutterSemanticsFlag>(0),
      // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
      .actions = static_cast<FlutterSemanticsAction>(0),
      .text_selection_base = -1,
      .text_selection_extent = -1,
      .label = label,
      .hint = "",
      .value = "",
      .increased_value = "",
      .decreased_value = "",
      .child_count = children ? children->size() : 0,
      .children_in_traversal_order = children ? children->data() : nullptr,
      .custom_accessibility_actions_count = 0,
      .tooltip = "",
      .flags2 = &kEmptyFlags,
  };
}

TEST(AccessibilityBridgeTest, BasicTest) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> children{1, 2};
  FlutterSemanticsNode2 root = CreateSemanticsNode(0, "root", &children);
  root.identifier = "identifier";
  FlutterSemanticsNode2 child1 = CreateSemanticsNode(1, "child 1");
  FlutterSemanticsNode2 child2 = CreateSemanticsNode(2, "child 2");

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(child1);
  bridge->AddFlutterSemanticsNodeUpdate(child2);
  bridge->CommitUpdates();

  auto root_node = bridge->GetFlutterPlatformNodeDelegateFromID(0).lock();
  auto child1_node = bridge->GetFlutterPlatformNodeDelegateFromID(1).lock();
  auto child2_node = bridge->GetFlutterPlatformNodeDelegateFromID(2).lock();
  EXPECT_EQ(root_node->GetChildCount(), 2);
  EXPECT_EQ(root_node->GetData().child_ids[0], 1);
  EXPECT_EQ(root_node->GetData().child_ids[1], 2);
  EXPECT_EQ(root_node->GetName(), "root");
  EXPECT_EQ(root_node->GetAuthorUniqueId(), u"identifier");

  EXPECT_EQ(child1_node->GetChildCount(), 0);
  EXPECT_EQ(child1_node->GetName(), "child 1");

  EXPECT_EQ(child2_node->GetChildCount(), 0);
  EXPECT_EQ(child2_node->GetName(), "child 2");
}

// Flutter used to assume that the accessibility root had ID 0.
// In a multi-view world, each view has its own accessibility root
// with a globally unique node ID.
TEST(AccessibilityBridgeTest, AccessibilityRootId) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> children{456, 789};
  FlutterSemanticsNode2 root = CreateSemanticsNode(123, "root", &children);
  FlutterSemanticsNode2 child1 = CreateSemanticsNode(456, "child 1");
  FlutterSemanticsNode2 child2 = CreateSemanticsNode(789, "child 2");

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(child1);
  bridge->AddFlutterSemanticsNodeUpdate(child2);
  bridge->CommitUpdates();

  auto root_node = bridge->GetFlutterPlatformNodeDelegateFromID(123).lock();
  auto child1_node = bridge->GetFlutterPlatformNodeDelegateFromID(456).lock();
  auto child2_node = bridge->GetFlutterPlatformNodeDelegateFromID(789).lock();
  auto fake_delegate = bridge->GetFlutterPlatformNodeDelegateFromID(0).lock();

  EXPECT_EQ(bridge->GetRootAsAXNode()->id(), 123);
  EXPECT_EQ(bridge->RootDelegate()->GetName(), "root");

  EXPECT_EQ(root_node->GetChildCount(), 2);
  EXPECT_EQ(root_node->GetData().child_ids[0], 456);
  EXPECT_EQ(root_node->GetData().child_ids[1], 789);
  EXPECT_EQ(root_node->GetName(), "root");

  EXPECT_EQ(child1_node->GetChildCount(), 0);
  EXPECT_EQ(child1_node->GetName(), "child 1");

  EXPECT_EQ(child2_node->GetChildCount(), 0);
  EXPECT_EQ(child2_node->GetName(), "child 2");

  ASSERT_FALSE(fake_delegate);
}

// Semantic nodes can be added in any order.
TEST(AccessibilityBridgeTest, AddOrder) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> root_children{34, 56};
  std::vector<int32_t> child2_children{78};
  std::vector<int32_t> child3_children{90};
  FlutterSemanticsNode2 root = CreateSemanticsNode(12, "root", &root_children);
  FlutterSemanticsNode2 child1 = CreateSemanticsNode(34, "child 1");
  FlutterSemanticsNode2 child2 =
      CreateSemanticsNode(56, "child 2", &child2_children);
  FlutterSemanticsNode2 child3 =
      CreateSemanticsNode(78, "child 3", &child3_children);
  FlutterSemanticsNode2 child4 = CreateSemanticsNode(90, "child 4");

  bridge->AddFlutterSemanticsNodeUpdate(child3);
  bridge->AddFlutterSemanticsNodeUpdate(child2);
  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(child1);
  bridge->AddFlutterSemanticsNodeUpdate(child4);
  bridge->CommitUpdates();

  auto root_node = bridge->GetFlutterPlatformNodeDelegateFromID(12).lock();
  auto child1_node = bridge->GetFlutterPlatformNodeDelegateFromID(34).lock();
  auto child2_node = bridge->GetFlutterPlatformNodeDelegateFromID(56).lock();
  auto child3_node = bridge->GetFlutterPlatformNodeDelegateFromID(78).lock();
  auto child4_node = bridge->GetFlutterPlatformNodeDelegateFromID(90).lock();

  EXPECT_EQ(bridge->GetRootAsAXNode()->id(), 12);
  EXPECT_EQ(bridge->RootDelegate()->GetName(), "root");

  EXPECT_EQ(root_node->GetChildCount(), 2);
  EXPECT_EQ(root_node->GetData().child_ids[0], 34);
  EXPECT_EQ(root_node->GetData().child_ids[1], 56);
  EXPECT_EQ(root_node->GetName(), "root");

  EXPECT_EQ(child1_node->GetChildCount(), 0);
  EXPECT_EQ(child1_node->GetName(), "child 1");

  EXPECT_EQ(child2_node->GetChildCount(), 1);
  EXPECT_EQ(child2_node->GetData().child_ids[0], 78);
  EXPECT_EQ(child2_node->GetName(), "child 2");

  EXPECT_EQ(child3_node->GetChildCount(), 1);
  EXPECT_EQ(child3_node->GetData().child_ids[0], 90);
  EXPECT_EQ(child3_node->GetName(), "child 3");

  EXPECT_EQ(child4_node->GetChildCount(), 0);
  EXPECT_EQ(child4_node->GetName(), "child 4");
}

TEST(AccessibilityBridgeTest, CanFireChildrenChangedCorrectly) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> children{1};
  FlutterSemanticsNode2 root = CreateSemanticsNode(0, "root", &children);
  FlutterSemanticsNode2 child1 = CreateSemanticsNode(1, "child 1");

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(child1);

  bridge->CommitUpdates();

  auto root_node = bridge->GetFlutterPlatformNodeDelegateFromID(0).lock();
  auto child1_node = bridge->GetFlutterPlatformNodeDelegateFromID(1).lock();
  EXPECT_EQ(root_node->GetChildCount(), 1);
  EXPECT_EQ(root_node->GetData().child_ids[0], 1);
  EXPECT_EQ(root_node->GetName(), "root");

  EXPECT_EQ(child1_node->GetChildCount(), 0);
  EXPECT_EQ(child1_node->GetName(), "child 1");
  bridge->accessibility_events.clear();

  // Add a child to root.
  root.child_count = 2;
  int32_t new_children[] = {1, 2};
  root.children_in_traversal_order = new_children;

  FlutterSemanticsNode2 child2 = CreateSemanticsNode(2, "child 2");

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(child2);
  bridge->CommitUpdates();

  root_node = bridge->GetFlutterPlatformNodeDelegateFromID(0).lock();

  EXPECT_EQ(root_node->GetChildCount(), 2);
  EXPECT_EQ(root_node->GetData().child_ids[0], 1);
  EXPECT_EQ(root_node->GetData().child_ids[1], 2);
  EXPECT_EQ(bridge->accessibility_events.size(), size_t{2});
  std::set<ui::AXEventGenerator::Event> actual_event{
      bridge->accessibility_events.begin(), bridge->accessibility_events.end()};
  EXPECT_THAT(actual_event,
              Contains(ui::AXEventGenerator::Event::CHILDREN_CHANGED));
  EXPECT_THAT(actual_event,
              Contains(ui::AXEventGenerator::Event::SUBTREE_CREATED));
}

TEST(AccessibilityBridgeTest, CanHandleSelectionChangeCorrectly) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();
  FlutterSemanticsNode2 root = CreateSemanticsNode(0, "root");
  auto flags = FlutterSemanticsFlags{
      .is_focused = FlutterTristate::kFlutterTristateTrue,
      .is_text_field = true,
  };
  root.flags2 = &flags;

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->CommitUpdates();

  const ui::AXTreeData& tree = bridge->GetAXTreeData();
  EXPECT_EQ(tree.sel_anchor_object_id, ui::AXNode::kInvalidAXID);
  bridge->accessibility_events.clear();

  // Update the selection.
  root.text_selection_base = 0;
  root.text_selection_extent = 5;
  bridge->AddFlutterSemanticsNodeUpdate(root);

  bridge->CommitUpdates();

  EXPECT_EQ(tree.sel_anchor_object_id, 0);
  EXPECT_EQ(tree.sel_anchor_offset, 0);
  EXPECT_EQ(tree.sel_focus_object_id, 0);
  EXPECT_EQ(tree.sel_focus_offset, 5);
  ASSERT_EQ(bridge->accessibility_events.size(), size_t{2});
  EXPECT_EQ(bridge->accessibility_events[0],
            ui::AXEventGenerator::Event::DOCUMENT_SELECTION_CHANGED);
  EXPECT_EQ(bridge->accessibility_events[1],
            ui::AXEventGenerator::Event::OTHER_ATTRIBUTE_CHANGED);
}

TEST(AccessibilityBridgeTest, DoesNotAssignEditableRootToSelectableText) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();
  FlutterSemanticsNode2 root = CreateSemanticsNode(0, "root");
  auto flags = FlutterSemanticsFlags{
      .is_text_field = true,
      .is_read_only = true,
  };
  root.flags2 = &flags;

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->CommitUpdates();

  auto root_node = bridge->GetFlutterPlatformNodeDelegateFromID(0).lock();

  EXPECT_FALSE(root_node->GetData().GetBoolAttribute(
      ax::mojom::BoolAttribute::kEditableRoot));
}

TEST(AccessibilityBridgeTest, SwitchHasSwitchRole) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();
  FlutterSemanticsNode2 root = CreateSemanticsNode(0, "root");
  auto flags = FlutterSemanticsFlags{
      .is_enabled = FlutterTristate::kFlutterTristateTrue,
      .is_toggled = FlutterTristate::kFlutterTristateFalse,
  };

  root.flags2 = &flags;
  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->CommitUpdates();

  auto root_node = bridge->GetFlutterPlatformNodeDelegateFromID(0).lock();
  EXPECT_EQ(root_node->GetData().role, ax::mojom::Role::kSwitch);
}

TEST(AccessibilityBridgeTest, SliderHasSliderRole) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();
  FlutterSemanticsNode2 root = CreateSemanticsNode(0, "root");
  auto flags = FlutterSemanticsFlags{
      .is_enabled = FlutterTristate::kFlutterTristateTrue,
      .is_focused = FlutterTristate::kFlutterTristateFalse,
      .is_slider = true,
  };

  root.flags2 = &flags;

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->CommitUpdates();

  auto root_node = bridge->GetFlutterPlatformNodeDelegateFromID(0).lock();
  EXPECT_EQ(root_node->GetData().role, ax::mojom::Role::kSlider);
}

// Ensure that checkboxes have their checked status set apropriately
// Previously, only Radios could have this flag updated
// Resulted in the issue seen at
// https://github.com/flutter/flutter/issues/96218
// As this fix involved code run on all platforms, it is included here.
TEST(AccessibilityBridgeTest, CanSetCheckboxChecked) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();
  FlutterSemanticsNode2 root = CreateSemanticsNode(0, "root");
  auto flags = FlutterSemanticsFlags{
      .is_checked = FlutterCheckState::kFlutterCheckStateTrue,
  };

  root.flags2 = &flags;
  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->CommitUpdates();

  auto root_node = bridge->GetFlutterPlatformNodeDelegateFromID(0).lock();
  EXPECT_EQ(root_node->GetData().role, ax::mojom::Role::kCheckBox);
  EXPECT_EQ(root_node->GetData().GetCheckedState(),
            ax::mojom::CheckedState::kTrue);
}

// Verify that a node can be moved from one parent to another.
TEST(AccessibilityBridgeTest, CanReparentNode) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> root_children{1};
  std::vector<int32_t> child1_children{2};
  FlutterSemanticsNode2 root = CreateSemanticsNode(0, "root", &root_children);
  FlutterSemanticsNode2 child1 =
      CreateSemanticsNode(1, "child 1", &child1_children);
  FlutterSemanticsNode2 child2 = CreateSemanticsNode(2, "child 2");

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(child1);
  bridge->AddFlutterSemanticsNodeUpdate(child2);
  bridge->CommitUpdates();
  bridge->accessibility_events.clear();

  // Reparent child2 from child1 to the root.
  child1.child_count = 0;
  child1.children_in_traversal_order = nullptr;

  int32_t new_root_children[] = {1, 2};
  root.child_count = 2;
  root.children_in_traversal_order = new_root_children;

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(child1);
  bridge->AddFlutterSemanticsNodeUpdate(child2);
  bridge->CommitUpdates();

  auto root_node = bridge->GetFlutterPlatformNodeDelegateFromID(0).lock();
  auto child1_node = bridge->GetFlutterPlatformNodeDelegateFromID(1).lock();
  auto child2_node = bridge->GetFlutterPlatformNodeDelegateFromID(2).lock();

  EXPECT_EQ(root_node->GetChildCount(), 2);
  EXPECT_EQ(root_node->GetData().child_ids[0], 1);
  EXPECT_EQ(root_node->GetData().child_ids[1], 2);
  EXPECT_EQ(root_node->GetName(), "root");

  EXPECT_EQ(child1_node->GetChildCount(), 0);
  EXPECT_EQ(child1_node->GetName(), "child 1");

  EXPECT_EQ(child2_node->GetChildCount(), 0);
  EXPECT_EQ(child2_node->GetName(), "child 2");

  ASSERT_EQ(bridge->accessibility_events.size(), size_t{5});

  // Child2 is moved from child1 to root.
  EXPECT_THAT(bridge->accessibility_events,
              Contains(ui::AXEventGenerator::Event::CHILDREN_CHANGED).Times(2));
  EXPECT_THAT(bridge->accessibility_events,
              Contains(ui::AXEventGenerator::Event::SUBTREE_CREATED).Times(1));

  // Child1 is no longer a parent. It loses its group role and disables its
  // 'clip children' attribute.
  EXPECT_THAT(
      bridge->accessibility_events,
      Contains(ui::AXEventGenerator::Event::OTHER_ATTRIBUTE_CHANGED).Times(1));
  EXPECT_THAT(bridge->accessibility_events,
              Contains(ui::AXEventGenerator::Event::ROLE_CHANGED).Times(1));
}

// A root node can be present in the tree without having a parent. Malformed or
// transient semantics updates must not make the reparenting check dereference
// that null parent pointer.
TEST(AccessibilityBridgeTest, IgnoresNodeWithoutParentWhenCheckingReparenting) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> root_children{1};
  FlutterSemanticsNode2 root = CreateSemanticsNode(0, "root", &root_children);
  FlutterSemanticsNode2 child = CreateSemanticsNode(1, "child");

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(child);
  bridge->CommitUpdates();

  ASSERT_NE(bridge->GetRootAsAXNode(), nullptr);
  ASSERT_EQ(bridge->GetRootAsAXNode()->id(), 0);
  ASSERT_EQ(bridge->GetRootAsAXNode()->parent(), nullptr);

  // The root is already in the tree and has no parent. This malformed update
  // exercises the guard in CreateRemoveReparentedNodesUpdate().
  std::vector<int32_t> invalid_children{0};
  child.child_count = static_cast<int32_t>(invalid_children.size());
  child.children_in_traversal_order = invalid_children.data();

  bridge->AddFlutterSemanticsNodeUpdate(child);
  bridge->CommitUpdates();

  EXPECT_EQ(bridge->GetRootAsAXNode()->id(), 0);
  auto child_delegate = bridge->GetFlutterPlatformNodeDelegateFromID(1).lock();
  ASSERT_TRUE(child_delegate);
  EXPECT_EQ(child_delegate->GetChildCount(), 0);
}

// Verify that multiple nodes can be moved to new parents.
TEST(AccessibilityBridgeTest, CanReparentMultipleNodes) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  int32_t root_id = 0;
  int32_t intermediary1_id = 1;
  int32_t intermediary2_id = 2;
  int32_t leaf1_id = 3;
  int32_t leaf2_id = 4;
  int32_t leaf3_id = 5;

  std::vector<int32_t> root_children{intermediary1_id, intermediary2_id};
  std::vector<int32_t> intermediary1_children{leaf1_id};
  std::vector<int32_t> intermediary2_children{leaf2_id, leaf3_id};
  FlutterSemanticsNode2 root =
      CreateSemanticsNode(root_id, "root", &root_children);
  FlutterSemanticsNode2 intermediary1 = CreateSemanticsNode(
      intermediary1_id, "intermediary 1", &intermediary1_children);
  FlutterSemanticsNode2 intermediary2 = CreateSemanticsNode(
      intermediary2_id, "intermediary 2", &intermediary2_children);
  FlutterSemanticsNode2 leaf1 = CreateSemanticsNode(leaf1_id, "leaf 1");
  FlutterSemanticsNode2 leaf2 = CreateSemanticsNode(leaf2_id, "leaf 2");
  FlutterSemanticsNode2 leaf3 = CreateSemanticsNode(leaf3_id, "leaf 3");

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(intermediary1);
  bridge->AddFlutterSemanticsNodeUpdate(intermediary2);
  bridge->AddFlutterSemanticsNodeUpdate(leaf1);
  bridge->AddFlutterSemanticsNodeUpdate(leaf2);
  bridge->AddFlutterSemanticsNodeUpdate(leaf3);
  bridge->CommitUpdates();
  bridge->accessibility_events.clear();

  // Swap intermediary 1's and intermediary2's children.
  int32_t new_intermediary1_children[] = {leaf2_id, leaf3_id};
  intermediary1.child_count = 2;
  intermediary1.children_in_traversal_order = new_intermediary1_children;

  int32_t new_intermediary2_children[] = {leaf1_id};
  intermediary2.child_count = 1;
  intermediary2.children_in_traversal_order = new_intermediary2_children;

  bridge->AddFlutterSemanticsNodeUpdate(intermediary1);
  bridge->AddFlutterSemanticsNodeUpdate(intermediary2);
  bridge->AddFlutterSemanticsNodeUpdate(leaf1);
  bridge->AddFlutterSemanticsNodeUpdate(leaf2);
  bridge->AddFlutterSemanticsNodeUpdate(leaf3);
  bridge->CommitUpdates();

  auto root_node = bridge->GetFlutterPlatformNodeDelegateFromID(root_id).lock();
  auto intermediary1_node =
      bridge->GetFlutterPlatformNodeDelegateFromID(intermediary1_id).lock();
  auto intermediary2_node =
      bridge->GetFlutterPlatformNodeDelegateFromID(intermediary2_id).lock();
  auto leaf1_node =
      bridge->GetFlutterPlatformNodeDelegateFromID(leaf1_id).lock();
  auto leaf2_node =
      bridge->GetFlutterPlatformNodeDelegateFromID(leaf2_id).lock();
  auto leaf3_node =
      bridge->GetFlutterPlatformNodeDelegateFromID(leaf3_id).lock();

  EXPECT_EQ(root_node->GetChildCount(), 2);
  EXPECT_EQ(root_node->GetData().child_ids[0], intermediary1_id);
  EXPECT_EQ(root_node->GetData().child_ids[1], intermediary2_id);
  EXPECT_EQ(root_node->GetName(), "root");

  EXPECT_EQ(intermediary1_node->GetChildCount(), 2);
  EXPECT_EQ(intermediary1_node->GetData().child_ids[0], leaf2_id);
  EXPECT_EQ(intermediary1_node->GetData().child_ids[1], leaf3_id);
  EXPECT_EQ(intermediary1_node->GetName(), "intermediary 1");

  EXPECT_EQ(intermediary2_node->GetChildCount(), 1);
  EXPECT_EQ(intermediary2_node->GetData().child_ids[0], leaf1_id);
  EXPECT_EQ(intermediary2_node->GetName(), "intermediary 2");

  EXPECT_EQ(leaf1_node->GetChildCount(), 0);
  EXPECT_EQ(leaf1_node->GetName(), "leaf 1");

  EXPECT_EQ(leaf2_node->GetChildCount(), 0);
  EXPECT_EQ(leaf2_node->GetName(), "leaf 2");

  EXPECT_EQ(leaf3_node->GetChildCount(), 0);
  EXPECT_EQ(leaf3_node->GetName(), "leaf 3");

  // Intermediary 1 and intermediary 2 have new children.
  // Leaf 1, 2, and 3 are all moved.
  ASSERT_EQ(bridge->accessibility_events.size(), size_t{5});
  EXPECT_THAT(bridge->accessibility_events,
              Contains(ui::AXEventGenerator::Event::CHILDREN_CHANGED).Times(2));
  EXPECT_THAT(bridge->accessibility_events,
              Contains(ui::AXEventGenerator::Event::SUBTREE_CREATED).Times(3));
}

// Verify that a node with a child can be moved from one parent to another.
TEST(AccessibilityBridgeTest, CanReparentNodeWithChild) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  int32_t root_id = 0;
  int32_t intermediary1_id = 1;
  int32_t intermediary2_id = 2;
  int32_t leaf1_id = 3;

  std::vector<int32_t> root_children{intermediary1_id, intermediary2_id};
  std::vector<int32_t> intermediary1_children{leaf1_id};
  FlutterSemanticsNode2 root =
      CreateSemanticsNode(root_id, "root", &root_children);
  FlutterSemanticsNode2 intermediary1 = CreateSemanticsNode(
      intermediary1_id, "intermediary 1", &intermediary1_children);
  FlutterSemanticsNode2 intermediary2 =
      CreateSemanticsNode(intermediary2_id, "intermediary 2");
  FlutterSemanticsNode2 leaf1 = CreateSemanticsNode(leaf1_id, "leaf 1");

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(intermediary1);
  bridge->AddFlutterSemanticsNodeUpdate(intermediary2);
  bridge->AddFlutterSemanticsNodeUpdate(leaf1);
  bridge->CommitUpdates();
  bridge->accessibility_events.clear();

  // Move intermediary1 from root to intermediary 2.
  int32_t new_root_children[] = {intermediary2_id};
  root.child_count = 1;
  root.children_in_traversal_order = new_root_children;

  int32_t new_intermediary2_children[] = {intermediary1_id};
  intermediary2.child_count = 1;
  intermediary2.children_in_traversal_order = new_intermediary2_children;

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(intermediary1);
  bridge->AddFlutterSemanticsNodeUpdate(intermediary2);
  bridge->AddFlutterSemanticsNodeUpdate(leaf1);
  bridge->CommitUpdates();

  auto root_node = bridge->GetFlutterPlatformNodeDelegateFromID(root_id).lock();
  auto intermediary1_node =
      bridge->GetFlutterPlatformNodeDelegateFromID(intermediary1_id).lock();
  auto intermediary2_node =
      bridge->GetFlutterPlatformNodeDelegateFromID(intermediary2_id).lock();
  auto leaf1_node =
      bridge->GetFlutterPlatformNodeDelegateFromID(leaf1_id).lock();

  EXPECT_EQ(root_node->GetChildCount(), 1);
  EXPECT_EQ(root_node->GetData().child_ids[0], intermediary2_id);
  EXPECT_EQ(root_node->GetName(), "root");

  EXPECT_EQ(intermediary2_node->GetChildCount(), 1);
  EXPECT_EQ(intermediary2_node->GetData().child_ids[0], intermediary1_id);
  EXPECT_EQ(intermediary2_node->GetName(), "intermediary 2");

  EXPECT_EQ(intermediary1_node->GetChildCount(), 1);
  EXPECT_EQ(intermediary1_node->GetData().child_ids[0], leaf1_id);
  EXPECT_EQ(intermediary1_node->GetName(), "intermediary 1");

  EXPECT_EQ(leaf1_node->GetChildCount(), 0);
  EXPECT_EQ(leaf1_node->GetName(), "leaf 1");

  ASSERT_EQ(bridge->accessibility_events.size(), size_t{5});

  EXPECT_THAT(bridge->accessibility_events,
              Contains(ui::AXEventGenerator::Event::CHILDREN_CHANGED).Times(2));
  EXPECT_THAT(bridge->accessibility_events,
              Contains(ui::AXEventGenerator::Event::SUBTREE_CREATED).Times(1));

  // Intermediary 2 becomes a parent node. It updates to group role and enables
  // its 'clip children' attribute.
  EXPECT_THAT(
      bridge->accessibility_events,
      Contains(ui::AXEventGenerator::Event::OTHER_ATTRIBUTE_CHANGED).Times(1));
  EXPECT_THAT(bridge->accessibility_events,
              Contains(ui::AXEventGenerator::Event::ROLE_CHANGED).Times(1));
}

// Verify that one update can move a node out of a subtree that another move in
// the same update detaches from the tree.
// See: https://github.com/flutter/flutter/issues/175041
TEST(AccessibilityBridgeTest, CanReparentNodeInsideReparentedSubtree) {
  // The bridge processes pending nodes in hash map order, so try both orders.
  for (bool add_inner_move_first : {false, true}) {
    SCOPED_TRACE(add_inner_move_first);
    std::shared_ptr<TestAccessibilityBridge> bridge =
        std::make_shared<TestAccessibilityBridge>();

    // 0 -> 1 -> 2 -> 3 -> 4
    std::vector<int32_t> node0_children{1};
    std::vector<int32_t> node1_children{2};
    std::vector<int32_t> node2_children{3};
    std::vector<int32_t> node3_children{4};
    FlutterSemanticsNode2 node0 =
        CreateSemanticsNode(0, "node 0", &node0_children);
    FlutterSemanticsNode2 node1 =
        CreateSemanticsNode(1, "node 1", &node1_children);
    FlutterSemanticsNode2 node2 =
        CreateSemanticsNode(2, "node 2", &node2_children);
    FlutterSemanticsNode2 node3 =
        CreateSemanticsNode(3, "node 3", &node3_children);
    FlutterSemanticsNode2 node4 = CreateSemanticsNode(4, "node 4");

    bridge->AddFlutterSemanticsNodeUpdate(node0);
    bridge->AddFlutterSemanticsNodeUpdate(node1);
    bridge->AddFlutterSemanticsNodeUpdate(node2);
    bridge->AddFlutterSemanticsNodeUpdate(node3);
    bridge->AddFlutterSemanticsNodeUpdate(node4);
    bridge->CommitUpdates();

    // New node 11 is inserted between 1 and 2, and node 4 moves from 3 to new
    // node 12 under 11:
    // 0 -> 1 -> 11 -> 2 -> 3
    //             \-> 12 -> 4
    std::vector<int32_t> new_node1_children{11};
    node1.child_count = new_node1_children.size();
    node1.children_in_traversal_order = new_node1_children.data();
    node3.child_count = 0;
    node3.children_in_traversal_order = nullptr;
    std::vector<int32_t> node11_children{2, 12};
    FlutterSemanticsNode2 node11 =
        CreateSemanticsNode(11, "node 11", &node11_children);
    std::vector<int32_t> node12_children{4};
    FlutterSemanticsNode2 node12 =
        CreateSemanticsNode(12, "node 12", &node12_children);

    std::vector<const FlutterSemanticsNode2*> outer_move{&node1, &node11,
                                                         &node2};
    std::vector<const FlutterSemanticsNode2*> inner_move{&node3, &node12,
                                                         &node4};
    if (add_inner_move_first) {
      std::swap(outer_move, inner_move);
    }
    for (const FlutterSemanticsNode2* node : outer_move) {
      bridge->AddFlutterSemanticsNodeUpdate(*node);
    }
    for (const FlutterSemanticsNode2* node : inner_move) {
      bridge->AddFlutterSemanticsNodeUpdate(*node);
    }
    bridge->CommitUpdates();

    auto node1_delegate =
        bridge->GetFlutterPlatformNodeDelegateFromID(1).lock();
    auto node11_delegate =
        bridge->GetFlutterPlatformNodeDelegateFromID(11).lock();
    auto node2_delegate =
        bridge->GetFlutterPlatformNodeDelegateFromID(2).lock();
    auto node3_delegate =
        bridge->GetFlutterPlatformNodeDelegateFromID(3).lock();
    auto node12_delegate =
        bridge->GetFlutterPlatformNodeDelegateFromID(12).lock();
    auto node4_delegate =
        bridge->GetFlutterPlatformNodeDelegateFromID(4).lock();
    ASSERT_TRUE(node1_delegate);
    ASSERT_TRUE(node11_delegate);
    ASSERT_TRUE(node2_delegate);
    ASSERT_TRUE(node3_delegate);
    ASSERT_TRUE(node12_delegate);
    ASSERT_TRUE(node4_delegate);

    EXPECT_EQ(node1_delegate->GetData().child_ids, std::vector<int32_t>({11}));
    EXPECT_EQ(node11_delegate->GetData().child_ids,
              std::vector<int32_t>({2, 12}));
    EXPECT_EQ(node2_delegate->GetData().child_ids, std::vector<int32_t>({3}));
    EXPECT_EQ(node3_delegate->GetChildCount(), 0);
    EXPECT_EQ(node12_delegate->GetData().child_ids, std::vector<int32_t>({4}));
    EXPECT_EQ(node4_delegate->GetName(), "node 4");

    // A later update must still be applied.
    node4.label = "node 4 updated";
    bridge->AddFlutterSemanticsNodeUpdate(node4);
    bridge->CommitUpdates();

    node4_delegate = bridge->GetFlutterPlatformNodeDelegateFromID(4).lock();
    ASSERT_TRUE(node4_delegate);
    EXPECT_EQ(node4_delegate->GetName(), "node 4 updated");
  }
}

// Verify that the bridge does not keep pointers into the caller's update.
TEST(AccessibilityBridgeTest, CopiesSemanticsFlags) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  FlutterSemanticsNode2 root = CreateSemanticsNode(0, "root");
  auto flags = FlutterSemanticsFlags{.is_button = true};
  root.flags2 = &flags;
  bridge->AddFlutterSemanticsNodeUpdate(root);

  flags.is_button = false;
  bridge->CommitUpdates();

  EXPECT_EQ(bridge->GetRootAsAXNode()->data().role, ax::mojom::Role::kButton);
}

// Verify that a rejected update does not break later updates.
TEST(AccessibilityBridgeTest, AppliesUpdatesAfterRejectedUpdate) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> root_children{1, 2};
  FlutterSemanticsNode2 root = CreateSemanticsNode(0, "root", &root_children);
  FlutterSemanticsNode2 node1 = CreateSemanticsNode(1, "node 1");
  FlutterSemanticsNode2 node2 = CreateSemanticsNode(2, "node 2");
  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(node1);
  bridge->AddFlutterSemanticsNodeUpdate(node2);
  bridge->CommitUpdates();

  // Node 1 claims a child that is neither in the tree nor in the update.
  std::vector<int32_t> invalid_children{99};
  node1.child_count = invalid_children.size();
  node1.children_in_traversal_order = invalid_children.data();
  bridge->AddFlutterSemanticsNodeUpdate(node1);
  const ui::AXTree* rejecting_tree = bridge->GetTree();
  bridge->CommitUpdates();
  EXPECT_NE(bridge->GetTree(), rejecting_tree);
  EXPECT_TRUE(bridge->GetFlutterPlatformNodeDelegateFromID(2).lock());
  EXPECT_TRUE(bridge->GetFlutterPlatformNodeDelegateFromID(99).expired());

  // Move node 2 under node 1.
  std::vector<int32_t> new_root_children{1};
  root.child_count = new_root_children.size();
  root.children_in_traversal_order = new_root_children.data();
  std::vector<int32_t> node1_children{2};
  node1.child_count = node1_children.size();
  node1.children_in_traversal_order = node1_children.data();
  node1.label = "node 1 updated";
  bridge->accessibility_events.clear();
  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(node1);
  bridge->AddFlutterSemanticsNodeUpdate(node2);
  bridge->CommitUpdates();

  auto node1_delegate = bridge->GetFlutterPlatformNodeDelegateFromID(1).lock();
  ASSERT_TRUE(node1_delegate);
  EXPECT_EQ(node1_delegate->GetName(), "node 1 updated");
  EXPECT_EQ(node1_delegate->GetData().child_ids, std::vector<int32_t>({2}));
  EXPECT_TRUE(bridge->GetFlutterPlatformNodeDelegateFromID(2).lock());
  EXPECT_FALSE(bridge->accessibility_events.empty());
}

TEST(AccessibilityBridgeTest, FirstUpdateWithNodeWithoutParent) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  // No node has node 9 as a child.
  std::vector<int32_t> root_children{1};
  std::vector<int32_t> node1_children{2};
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(9, "node 9"));
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(0, "root", &root_children));
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(1, "node 1", &node1_children));
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(2, "node 2"));
  bridge->CommitUpdates();

  EXPECT_EQ(bridge->GetRootAsAXNode()->id(), 0);
  EXPECT_TRUE(bridge->GetFlutterPlatformNodeDelegateFromID(2).lock());
  EXPECT_TRUE(bridge->GetFlutterPlatformNodeDelegateFromID(9).expired());

  // The tree accepts updates of single nodes again.
  const ui::AXTree* tree = bridge->GetTree();
  bridge->accessibility_events.clear();
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(2, "new name"));
  bridge->CommitUpdates();
  EXPECT_THAT(bridge->accessibility_events,
              Contains(ui::AXEventGenerator::Event::NAME_CHANGED));
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(1, "node 1", &node1_children));
  bridge->CommitUpdates();
  EXPECT_EQ(bridge->GetTree(), tree);
  auto node2 = bridge->GetFlutterPlatformNodeDelegateFromID(2).lock();
  ASSERT_TRUE(node2);
  EXPECT_EQ(node2->GetName(), "new name");
}

// An open menu is a traversal child of its button. If the button gets a new
// semantics node, the framework sends neither the menu nor the old button.
TEST(AccessibilityBridgeTest, MovedNodeIsNotInUpdate) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> root_children{1};
  std::vector<int32_t> menu{3};
  std::vector<int32_t> menu_items{4, 5};
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(0, "root", &root_children));
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(1, "old button", &menu));
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(3, "menu", &menu_items));
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(4, "item 1"));
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(5, "item 2"));
  bridge->CommitUpdates();

  std::vector<int32_t> new_root_children{2};
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(0, "root", &new_root_children));
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(2, "new button", &menu));
  bridge->CommitUpdates();

  EXPECT_TRUE(bridge->GetFlutterPlatformNodeDelegateFromID(1).expired());
  auto button = bridge->GetFlutterPlatformNodeDelegateFromID(2).lock();
  ASSERT_TRUE(button);
  EXPECT_EQ(button->GetData().child_ids, menu);
  auto item = bridge->GetFlutterPlatformNodeDelegateFromID(5).lock();
  ASSERT_TRUE(item);
  EXPECT_EQ(item->GetName(), "item 2");
}

TEST(AccessibilityBridgeTest, OldParentOfMovedNodeIsNotInUpdate) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> root_children{1, 2};
  std::vector<int32_t> moved{3};
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(0, "root", &root_children));
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(1, "node 1", &moved));
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(2, "node 2"));
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(3, "node 3"));
  bridge->CommitUpdates();

  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(2, "node 2", &moved));
  bridge->CommitUpdates();

  auto node1 = bridge->GetFlutterPlatformNodeDelegateFromID(1).lock();
  auto node2 = bridge->GetFlutterPlatformNodeDelegateFromID(2).lock();
  ASSERT_TRUE(node1);
  ASSERT_TRUE(node2);
  EXPECT_EQ(node1->GetChildCount(), 0);
  EXPECT_EQ(node2->GetData().child_ids, moved);
  auto node3 = bridge->GetFlutterPlatformNodeDelegateFromID(3).lock();
  ASSERT_TRUE(node3);
  EXPECT_EQ(node3->GetName(), "node 3");

  // Remove node 3. Another rebuild does not bring it back under node 1.
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(2, "node 2"));
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(9, "node 9"));
  bridge->CommitUpdates();
  EXPECT_TRUE(bridge->GetFlutterPlatformNodeDelegateFromID(3).expired());
}

// The button of an open menu can leave the tree and come back. The framework
// does not send the menu again.
TEST(AccessibilityBridgeTest, NodeComesBackWithoutUpdate) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> root_children{1};
  std::vector<int32_t> menu{2};
  FlutterSemanticsNode2 root = CreateSemanticsNode(0, "root", &root_children);
  FlutterSemanticsNode2 button = CreateSemanticsNode(1, "button", &menu);
  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(button);
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(2, "menu"));
  bridge->CommitUpdates();
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(0, "root"));
  bridge->CommitUpdates();
  EXPECT_TRUE(bridge->GetFlutterPlatformNodeDelegateFromID(2).expired());

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->AddFlutterSemanticsNodeUpdate(button);
  bridge->CommitUpdates();
  auto menu_delegate = bridge->GetFlutterPlatformNodeDelegateFromID(2).lock();
  ASSERT_TRUE(menu_delegate);
  EXPECT_EQ(menu_delegate->GetName(), "menu");
}

// A node without a parent makes ui::AXTree reject an update.
void AddRejectedNode(TestAccessibilityBridge& bridge) {
  bridge.AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(99, "no parent"));
}

TEST(AccessibilityBridgeTest, RebuildKeepsFocusAndSelection) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  FlutterSemanticsFlags focused_flags{
      .is_focused = FlutterTristate::kFlutterTristateTrue,
      .is_text_field = true,
  };
  FlutterSemanticsFlags unfocused_flags{
      .is_focused = FlutterTristate::kFlutterTristateFalse,
      .is_text_field = true,
  };
  std::vector<int32_t> root_children{1, 2};
  FlutterSemanticsNode2 field1 = CreateSemanticsNode(1, "field 1");
  field1.flags2 = &focused_flags;
  field1.text_selection_base = 1;
  field1.text_selection_extent = 3;
  FlutterSemanticsNode2 field2 = CreateSemanticsNode(2, "field 2");
  field2.flags2 = &unfocused_flags;
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(0, "root", &root_children));
  bridge->AddFlutterSemanticsNodeUpdate(field1);
  bridge->AddFlutterSemanticsNodeUpdate(field2);
  bridge->CommitUpdates();
  ASSERT_EQ(bridge->GetAXTreeData().focus_id, 1);
  ASSERT_EQ(bridge->GetAXTreeData().sel_focus_object_id, 1);

  // The focus stays. The new element of the node is announced.
  bridge->accessibility_events.clear();
  AddRejectedNode(*bridge);
  bridge->CommitUpdates();
  EXPECT_EQ(bridge->GetAXTreeData().focus_id, 1);
  EXPECT_EQ(bridge->GetAXTreeData().sel_anchor_object_id, 1);
  EXPECT_EQ(bridge->GetAXTreeData().sel_anchor_offset, 1);
  EXPECT_EQ(bridge->GetAXTreeData().sel_focus_offset, 3);
  EXPECT_THAT(bridge->accessibility_events,
              Contains(ui::AXEventGenerator::Event::FOCUS_CHANGED));

  // The focus moves in the rejected update.
  field1.flags2 = &unfocused_flags;
  field2.flags2 = &focused_flags;
  field2.text_selection_base = 4;
  field2.text_selection_extent = 4;
  bridge->accessibility_events.clear();
  bridge->AddFlutterSemanticsNodeUpdate(field1);
  bridge->AddFlutterSemanticsNodeUpdate(field2);
  AddRejectedNode(*bridge);
  bridge->CommitUpdates();
  EXPECT_EQ(bridge->GetAXTreeData().focus_id, 2);
  EXPECT_EQ(bridge->GetAXTreeData().sel_focus_object_id, 2);
  EXPECT_EQ(bridge->GetAXTreeData().sel_focus_offset, 4);
  EXPECT_THAT(bridge->accessibility_events,
              Contains(ui::AXEventGenerator::Event::FOCUS_CHANGED));
  EXPECT_THAT(
      bridge->accessibility_events,
      Contains(ui::AXEventGenerator::Event::DOCUMENT_SELECTION_CHANGED));

  // The focused node leaves in the rejected update.
  ui::AXActionData focus;
  focus.action = ax::mojom::Action::kFocus;
  bridge->GetFlutterPlatformNodeDelegateFromID(2)
      .lock()
      ->AccessibilityPerformAction(focus);
  std::vector<int32_t> one_child{1};
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(0, "root", &one_child));
  AddRejectedNode(*bridge);
  bridge->CommitUpdates();
  EXPECT_EQ(bridge->GetAXTreeData().focus_id, ui::AXNode::kInvalidAXID);
  EXPECT_EQ(bridge->GetAXTreeData().sel_focus_object_id,
            ui::AXNode::kInvalidAXID);

  // A new node with the same ID does not get the focus of the old node.
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(0, "root", &root_children));
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(2, "new node"));
  bridge->CommitUpdates();
  bridge->performed_actions.clear();
  bridge->GetFlutterPlatformNodeDelegateFromID(1)
      .lock()
      ->AccessibilityPerformAction(focus);
  EXPECT_EQ(bridge->performed_actions,
            std::vector<FlutterSemanticsAction>(
                {kFlutterSemanticsActionDidGainAccessibilityFocus}));
}

TEST(AccessibilityBridgeTest, RebuildKeepsRootId) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> children{456};
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(123, "root", &children));
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(456, "child"));
  bridge->CommitUpdates();
  AddRejectedNode(*bridge);
  bridge->CommitUpdates();

  EXPECT_EQ(bridge->GetRootAsAXNode()->id(), 123);
  EXPECT_TRUE(bridge->GetFlutterPlatformNodeDelegateFromID(456).lock());
}

TEST(AccessibilityBridgeTest, NodeWithoutParentDoesNotTakeChildren) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> children{1};
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(0, "root", &children));
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(1, "child"));
  bridge->CommitUpdates();
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(99, "no parent", &children));
  bridge->CommitUpdates();

  auto root = bridge->GetFlutterPlatformNodeDelegateFromID(0).lock();
  ASSERT_TRUE(root);
  EXPECT_EQ(root->GetData().child_ids, children);
  EXPECT_TRUE(bridge->GetFlutterPlatformNodeDelegateFromID(1).lock());
}

TEST(AccessibilityBridgeTest, TwoParentsInOneUpdate) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> root_children{1, 2};
  std::vector<int32_t> child{3};
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(0, "root", &root_children));
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(1, "node 1", &child));
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(2, "node 2", &child));
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(3, "node 3"));
  bridge->CommitUpdates();

  // One of them has node 3. If that one drops it, node 3 is gone, also after
  // another rebuild.
  auto node3 = bridge->GetFlutterPlatformNodeDelegateFromID(3).lock();
  ASSERT_TRUE(node3);
  const int32_t parent_id = node3->GetAXNode()->parent()->id();
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(parent_id, "parent"));
  AddRejectedNode(*bridge);
  bridge->CommitUpdates();
  EXPECT_TRUE(bridge->GetFlutterPlatformNodeDelegateFromID(3).expired());
}

TEST(AccessibilityBridgeTest, IgnoresInvalidChildId) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> children{ui::AXNode::kInvalidAXID, 1};
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(0, "root", &children));
  bridge->AddFlutterSemanticsNodeUpdate(
      CreateSemanticsNode(ui::AXNode::kInvalidAXID, "invalid"));
  bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(1, "child"));
  bridge->CommitUpdates();

  EXPECT_EQ(bridge->GetRootAsAXNode()->id(), 0);
  EXPECT_TRUE(bridge->GetFlutterPlatformNodeDelegateFromID(1).lock());
}

// The order of the updates must not decide if the child stays in the tree.
TEST(AccessibilityBridgeTest, TwoParentsInOneUpdateKeepTheChild) {
  std::vector<int32_t> order{0, 1, 2};
  do {
    std::shared_ptr<TestAccessibilityBridge> bridge =
        std::make_shared<TestAccessibilityBridge>();

    std::vector<int32_t> root_children{1, 2};
    std::vector<int32_t> shared{3};
    std::vector<FlutterSemanticsNode2> nodes{
        CreateSemanticsNode(0, "root", &root_children),
        CreateSemanticsNode(1, "node 1", &shared),
        CreateSemanticsNode(2, "node 2", &shared),
    };
    bridge->AddFlutterSemanticsNodeUpdate(nodes[0]);
    bridge->AddFlutterSemanticsNodeUpdate(nodes[1]);
    bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(2, "node 2"));
    bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(3, "node 3"));
    bridge->CommitUpdates();

    for (int32_t id : order) {
      bridge->AddFlutterSemanticsNodeUpdate(nodes[id]);
    }
    bridge->CommitUpdates();

    auto node1 = bridge->GetFlutterPlatformNodeDelegateFromID(1).lock();
    auto node2 = bridge->GetFlutterPlatformNodeDelegateFromID(2).lock();
    auto node3 = bridge->GetFlutterPlatformNodeDelegateFromID(3).lock();
    ASSERT_TRUE(node1);
    ASSERT_TRUE(node2);
    ASSERT_TRUE(node3);
    EXPECT_EQ(node3->GetName(), "node 3");
    EXPECT_EQ(node1->GetChildCount() + node2->GetChildCount(), 1);

    // Then only node 1 has the child.
    bridge->AddFlutterSemanticsNodeUpdate(nodes[1]);
    bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(2, "node 2"));
    bridge->AddFlutterSemanticsNodeUpdate(CreateSemanticsNode(3, "node 3"));
    bridge->CommitUpdates();
    node1 = bridge->GetFlutterPlatformNodeDelegateFromID(1).lock();
    ASSERT_TRUE(node1);
    EXPECT_EQ(node1->GetData().child_ids, shared);
  } while (std::next_permutation(order.begin(), order.end()));
}

TEST(AccessibilityBridgeTest, AXTreeManagerTest) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  ui::AXTreeID tree_id = bridge->GetTreeID();
  ui::AXTreeManager* manager =
      ui::AXTreeManagerMap::GetInstance().GetManager(tree_id);
  ASSERT_EQ(manager, static_cast<ui::AXTreeManager*>(bridge.get()));
}

TEST(AccessibilityBridgeTest, LineBreakingObjectTest) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  const int32_t root_id = 0;

  FlutterSemanticsNode2 root = CreateSemanticsNode(root_id, "root", {});

  bridge->AddFlutterSemanticsNodeUpdate(root);
  bridge->CommitUpdates();

  auto root_node = bridge->GetFlutterPlatformNodeDelegateFromID(root_id).lock();
  auto root_data = root_node->GetData();
  EXPECT_TRUE(root_data.HasBoolAttribute(
      ax::mojom::BoolAttribute::kIsLineBreakingObject));
  EXPECT_TRUE(root_data.GetBoolAttribute(
      ax::mojom::BoolAttribute::kIsLineBreakingObject));
}

TEST(AccessibilityBridgeTest, IsSelectedAttribute) {
  std::shared_ptr<TestAccessibilityBridge> bridge =
      std::make_shared<TestAccessibilityBridge>();

  std::vector<int32_t> children{1, 2};
  FlutterSemanticsNode2 node0 = CreateSemanticsNode(0, "node 0", &children);
  auto flags0 = FlutterSemanticsFlags{
      .is_selected = FlutterTristate::kFlutterTristateNone,
  };
  node0.flags2 = &flags0;

  FlutterSemanticsNode2 node1 = CreateSemanticsNode(1, "node 1");
  auto flags1 = FlutterSemanticsFlags{
      .is_selected = FlutterTristate::kFlutterTristateTrue,
  };
  node1.flags2 = &flags1;

  FlutterSemanticsNode2 node2 = CreateSemanticsNode(2, "node 2");
  auto flags2 = FlutterSemanticsFlags{
      .is_selected = FlutterTristate::kFlutterTristateFalse,
  };
  node2.flags2 = &flags2;

  bridge->AddFlutterSemanticsNodeUpdate(node0);
  bridge->AddFlutterSemanticsNodeUpdate(node1);
  bridge->AddFlutterSemanticsNodeUpdate(node2);
  bridge->CommitUpdates();

  auto delegate0 = bridge->GetFlutterPlatformNodeDelegateFromID(0).lock();
  auto delegate1 = bridge->GetFlutterPlatformNodeDelegateFromID(1).lock();
  auto delegate2 = bridge->GetFlutterPlatformNodeDelegateFromID(2).lock();

  // For kFlutterTristateNone, selected should be false.
  EXPECT_FALSE(delegate0->GetData().GetBoolAttribute(
      ax::mojom::BoolAttribute::kSelected));
  // For kFlutterTristateTrue, selected should be true.
  EXPECT_TRUE(delegate1->GetData().GetBoolAttribute(
      ax::mojom::BoolAttribute::kSelected));
  // For kFlutterTristateFalse, selected should be false.
  EXPECT_FALSE(delegate2->GetData().GetBoolAttribute(
      ax::mojom::BoolAttribute::kSelected));
}

}  // namespace testing
}  // namespace flutter
