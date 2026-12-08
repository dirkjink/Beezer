/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// The alert that asks for a line of text (the archive's password): it answers
// its target with the button and the text; the last button needs text, Escape
// is the first button.

#include <beezer/input_alert.hpp>

#include <beezer/private/ui_test.hpp>

#include <gtest/gtest.h>
#include <libngui/AppDefs.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Looper.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/test/Driver.hpp>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace ngui;
using namespace ngui::test;
using beezer_test::RecordingApp;
using beezer_test::UiEnvironment;

constexpr uint32 kAnswer = 'answ';

class InputAlertTest : public testing::Test {
 protected:
  // Shows the alert with \a initialText, answering the application.
  WindowRef Show(const char* initialText) {
    auto alert = std::make_unique<InputAlert>(
        "Password", "Password:", initialText, true, "Cancel", "Clear", "OK",
        AppMessenger(), std::make_unique<BMessage>(kAnswer));
    alert->Show();
    (void)BLooper::Run(std::move(alert));
    EXPECT_TRUE(fDriver.WaitForIdle().has_value());
    return fDriver.Window("Password");
  }

  // The answers the application got: "<button> <text>"
  std::vector<std::string> Answers() {
    (void)fDriver.WaitForIdle();
    std::vector<std::string> answers;
    for (const BMessage& message : fApp.Messages()) {
      if (message.what == kAnswer) {
        answers.push_back(std::to_string(message.GetInt32(kButtonIndex, -1)) +
                          " " + std::string(message.GetString(kInputText, "")));
      }
    }
    return answers;
  }

  UiEnvironment fEnvironment;
  RecordingApp fApp;
  Driver fDriver{fApp};
};

TEST_F(InputAlertTest, AnswersWithTheButtonAndTheText) {
  // What is tested: The InputAlert (as Beezer asks for a password) with an
  // empty field, typing
  //   "secret" and clicking OK.
  // Success criteria: OK is disabled while the field is empty and enabled after
  // typing; the field
  //   holds "secret"; the alert closes and its target gets one answer: button 2
  //   with the text "secret".
  // Why it matters: The text typed into the alert must reach Beezer unchanged,
  // and OK must not
  //   let an empty answer through.
  WindowRef alert = Show("");
  ASSERT_TRUE(alert.IsValid());
  ViewRef ok = alert.FindByLabel("OK");
  EXPECT_FALSE(ok.IsEnabled()) << "OK needs text";

  ASSERT_TRUE(
      fDriver.Type(alert.Find("InputAlert:Input"), "secret").has_value());
  ASSERT_TRUE(fDriver.WaitForIdle().has_value());
  EXPECT_EQ(alert.Find("InputAlert:Input")
                .With<BTextControl>([](BTextControl& control) {
                  return std::string(control.Text());
                })
                .value_or("?"),
            "secret");
  EXPECT_TRUE(ok.IsEnabled());
  ASSERT_TRUE(fDriver.Click(ok).has_value());
  EXPECT_TRUE(beezer_test::WaitUntilClosed(alert));
  EXPECT_EQ(Answers(), (std::vector<std::string>{"2 secret"}));
}

TEST_F(InputAlertTest, EscapeIsTheFirstButton) {
  // What is tested: Escape in the InputAlert with the initial text "old".
  // Success criteria: OK is enabled (there is text); Escape closes the alert,
  // answering button 0
  //   with the text "old".
  // Why it matters: Escape must mean the first button (Cancel); mapped to
  // another button it would
  //   act on a prompt the user meant to dismiss.
  WindowRef alert = Show("old");
  ASSERT_TRUE(alert.IsValid());
  EXPECT_TRUE(alert.FindByLabel("OK").IsEnabled());
  ASSERT_TRUE(fDriver.Key(keys::kEscape).has_value());
  EXPECT_TRUE(beezer_test::WaitUntilClosed(alert));
  EXPECT_EQ(Answers(), (std::vector<std::string>{"0 old"}));
}

TEST_F(InputAlertTest, ClearIsTheMiddleButton) {
  // What is tested: A click on the middle button "Clear" of the InputAlert.
  // Success criteria: The alert closes, answering button 1 with the text "old".
  // Why it matters: The callers tell the buttons apart by their index only;
  // mixed-up indexes
  //   would make Beezer do something else than the button pressed says.
  WindowRef alert = Show("old");
  ASSERT_TRUE(fDriver.Click(alert.FindByLabel("Clear")).has_value());
  EXPECT_TRUE(beezer_test::WaitUntilClosed(alert));
  EXPECT_EQ(Answers(), (std::vector<std::string>{"1 old"}));
}

}  // namespace
