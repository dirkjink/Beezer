/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// The about window: Beezer's picture with the credits scrolling over it, closed by a click or a
// key.

#include <ngui/Window.h>
#include <ngui/platform/HeadlessPlatform.h>
#include <ngui/test/Driver.h>
#include <ngui/test/GTest.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <memory>

#include "AboutWindow.h"
#include "LangStrings.h"
#include "UiTest.h"


namespace {


using namespace ngui;
using namespace ngui::test;
using namespace std::chrono_literals;
using beezer_test::RecordingApp;
using beezer_test::UiEnvironment;


class AboutWindowTest : public testing::Test {
protected:
	void Open()
	{
		auto window = std::make_unique<AboutWindow>("2026-12-01");
		window->Show();
		fWindow = *BLooper::Run(std::move(window));
		ASSERT_TRUE(fDriver.WaitForIdle().has_value());
	}

	UiEnvironment fEnvironment;
	RecordingApp fApp;
	Driver fDriver{fApp};
	BMessenger fWindow;
};


TEST_F(AboutWindowTest, ShowsPictureAndCredits)
{
	Open();
	WindowRef window = fDriver.Window(str(S_ABOUT_TITLE));
	ASSERT_TRUE(window.IsValid());
	EXPECT_EQ(window.Frame().Width(), 320);

	ViewRef credits = window.Find("AboutWindow:CreditsView");
	ASSERT_TRUE(credits.IsValid());
	EXPECT_NE(credits.Text().find("2026-12-01"), std::string::npos);
	EXPECT_NE(credits.Text().find(str(S_ABOUT_CREDITS)), std::string::npos);

	EXPECT_IMAGE_SNAPSHOT(window, "AboutWindow", beezer_test::WindowSnapshot());

	// the credits come up from the bottom, their headings in color
	ASSERT_TRUE(fDriver.Advance(std::chrono::microseconds(K_SCROLL_DELAY) * 150).has_value());
	ASSERT_TRUE(fDriver.WaitForIdle().has_value());
	EXPECT_IMAGE_SNAPSHOT(window, "AboutWindow_scrolled", beezer_test::WindowSnapshot());
}


TEST_F(AboutWindowTest, CreditsScroll)
{
	Open();
	WindowRef window = fDriver.Window(str(S_ABOUT_TITLE));
	ViewRef credits = window.Find("AboutWindow:CreditsView");
	float before = -1, after = -1;
	ASSERT_TRUE(credits.Run([&](BView& view) { before = view.Bounds().y0; }).has_value());

	// one pixel per step of the runner (K_SCROLL_DELAY)
	ASSERT_TRUE(fDriver.Advance(std::chrono::microseconds(K_SCROLL_DELAY) * 10).has_value());
	ASSERT_TRUE(fDriver.WaitForIdle().has_value());
	ASSERT_TRUE(credits.Run([&](BView& view) { after = view.Bounds().y0; }).has_value());
	EXPECT_EQ(after - before, 10);
}


TEST_F(AboutWindowTest, ClickCloses)
{
	Open();
	WindowRef window = fDriver.Window(str(S_ABOUT_TITLE));
	// the window closes when the button goes down, so the release that follows may find it gone
	// already (then ClickAt() reports an error)
	(void)fDriver.ClickAt(window, {160, 60});
	ASSERT_TRUE(fDriver.WaitForIdle().has_value());

	EXPECT_TRUE(beezer_test::WaitUntilClosed(window));
	const std::vector<uint32> commands = fApp.Commands();
	EXPECT_NE(std::find(commands.begin(), commands.end(), (uint32)M_CLOSE_ABOUT), commands.end());
}


} // namespace
