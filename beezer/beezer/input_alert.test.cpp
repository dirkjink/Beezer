/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// The alert that asks for a line of text (the archive's password): it answers
// its target with the button and the text; the last button needs text, Escape
// is the first button.

#include <beezer/input_alert.hpp>

#include <beezer/private/ui_test.hpp>

#include <SupportDefs.h>
#include <gtest/gtest.h>
#include <libngui/application.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/looper.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/test/driver.hpp>
#include <libngui/widgets/text_field.hpp>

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
        app_messenger(), std::make_unique<Message>(expected_answer));
    alert->show();
    (void)Looper::run(std::move(alert));
    EXPECT_TRUE(driver_.wait_for_idle().has_value());
    return driver_.window("Password");
  }

  // The answers the application got: "<button> <text>"
  std::vector<std::string> answers() {
    (void)driver_.wait_for_idle();
    std::vector<std::string> answers;
    for (const Message& message : app_.messages()) {
      if (message.what == expected_answer) {
        answers.push_back(
            std::to_string(message.get_int32(button_index_field, -1)) + " " +
            std::string(message.get_string(input_text_field, "")));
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
  ASSERT_TRUE(alert.is_valid());
  const ViewRef ok = alert.find_by_label("OK");
  EXPECT_FALSE(ok.is_enabled()) << "OK needs text";

  ASSERT_TRUE(
      driver_.type(alert.find("InputAlert:Input"), "secret").has_value());
  ASSERT_TRUE(driver_.wait_for_idle().has_value());
  EXPECT_EQ(alert.find("InputAlert:Input")
                .with<widgets::TextField>([](widgets::TextField& control) {
                  return std::string(control.text());
                })
                .value_or("?"),
            "secret");
  EXPECT_TRUE(ok.is_enabled());
  ASSERT_TRUE(driver_.click(ok).has_value());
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
  ASSERT_TRUE(alert.is_valid());
  EXPECT_TRUE(alert.find_by_label("OK").is_enabled());
  // the alert closes when Escape goes down, so the release that follows may
  // find it gone already (then key() reports an error); what counts is the
  // answer below
  (void)driver_.key(keys::escape);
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
  ASSERT_TRUE(driver_.click(alert.find_by_label("Clear")).has_value());
  EXPECT_TRUE(details::wait_until_closed(alert));
  EXPECT_EQ(answers(), (std::vector<std::string>{"1 old"}));
}

}  // namespace

}  // namespace beezer_app
