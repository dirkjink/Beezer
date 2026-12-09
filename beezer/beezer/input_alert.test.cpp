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
#include <libngui/Application.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Looper.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/SupportDefs.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/test/Driver.hpp>

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace beezer_app {

namespace {

using namespace ngui;
using namespace ngui::test;
using details::RecordingApp;
using details::UiEnvironment;

constexpr uint32 expected_answer = 'answ';

class InputAlertTest : public testing::Test {
 protected:
  // Shows the alert with \a initialText, answering the application.
  WindowRef show(const char* initial_text) {
    auto alert = std::make_unique<InputAlert>(
        "Password", "Password:", initial_text, true, "Cancel", "Clear", "OK",
        AppMessenger(), std::make_unique<BMessage>(expected_answer));
    alert->Show();
    (void)BLooper::Run(std::move(alert));
    EXPECT_TRUE(driver_.WaitForIdle().has_value());
    return driver_.Window("Password");
  }

  // The answers the application got: "<button> <text>"
  std::vector<std::string> answers() {
    (void)driver_.WaitForIdle();
    std::vector<std::string> answers;
    for (const BMessage& message : app_.messages()) {
      if (message.what == expected_answer) {
        answers.push_back(
            std::to_string(message.GetInt32(button_index_field, -1)) + " " +
            std::string(message.GetString(input_text_field, "")));
      }
    }
    return answers;
  }

  UiEnvironment environment_;
  RecordingApp app_;
  Driver driver_{app_};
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
  const WindowRef alert = show("");
  ASSERT_TRUE(alert.IsValid());
  const ViewRef ok = alert.FindByLabel("OK");
  EXPECT_FALSE(ok.IsEnabled()) << "OK needs text";

  ASSERT_TRUE(
      driver_.Type(alert.Find("InputAlert:Input"), "secret").has_value());
  ASSERT_TRUE(driver_.WaitForIdle().has_value());
  EXPECT_EQ(alert.Find("InputAlert:Input")
                .With<BTextControl>([](BTextControl& control) {
                  return std::string(control.Text());
                })
                .value_or("?"),
            "secret");
  EXPECT_TRUE(ok.IsEnabled());
  ASSERT_TRUE(driver_.Click(ok).has_value());
  EXPECT_TRUE(details::wait_until_closed(alert));
  EXPECT_EQ(answers(), (std::vector<std::string>{"2 secret"}));
}

TEST_F(InputAlertTest, EscapeIsTheFirstButton) {
  // What is tested: Escape in the InputAlert with the initial text "old".
  // Success criteria: OK is enabled (there is text); Escape closes the alert,
  // answering button 0
  //   with the text "old".
  // Why it matters: Escape must mean the first button (Cancel); mapped to
  // another button it would
  //   act on a prompt the user meant to dismiss.
  const WindowRef alert = show("old");
  ASSERT_TRUE(alert.IsValid());
  EXPECT_TRUE(alert.FindByLabel("OK").IsEnabled());
  ASSERT_TRUE(driver_.Key(keys::kEscape).has_value());
  EXPECT_TRUE(details::wait_until_closed(alert));
  EXPECT_EQ(answers(), (std::vector<std::string>{"0 old"}));
}

TEST_F(InputAlertTest, ClearIsTheMiddleButton) {
  // What is tested: A click on the middle button "Clear" of the InputAlert.
  // Success criteria: The alert closes, answering button 1 with the text "old".
  // Why it matters: The callers tell the buttons apart by their index only;
  // mixed-up indexes
  //   would make Beezer do something else than the button pressed says.
  const WindowRef alert = show("old");
  ASSERT_TRUE(driver_.Click(alert.FindByLabel("Clear")).has_value());
  EXPECT_TRUE(details::wait_until_closed(alert));
  EXPECT_EQ(answers(), (std::vector<std::string>{"1 old"}));
}

}  // namespace

}  // namespace beezer_app
