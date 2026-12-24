#include "util/message_window.h"

#include <gtest/gtest.h>
#include <wil/win32_helpers.h>

namespace util {
namespace {

// Another engine in the process, or other code, may unregister the shared
// window class between two webviews.
TEST(MessageWindowTest, CreatesAWindowAfterTheClassWasUnregistered) {
  auto first = CreateMessageWindow();
  ASSERT_TRUE(first);
  wchar_t class_name[256] = {};
  ASSERT_GT(GetClassName(first.get(), class_name, 256), 0);
  first.reset();
  ASSERT_TRUE(UnregisterClass(class_name, wil::GetModuleInstanceHandle()));

  EXPECT_TRUE(CreateMessageWindow());
}

TEST(MessageWindowTest, CreatesSeveralWindowsAtOnce) {
  const auto first = CreateMessageWindow();
  const auto second = CreateMessageWindow();
  ASSERT_TRUE(first);
  ASSERT_TRUE(second);
  EXPECT_NE(first.get(), second.get());
}

}  // namespace
}  // namespace util
