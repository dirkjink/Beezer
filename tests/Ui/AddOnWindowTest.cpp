/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// QuickCreate: an archive of the files given (Haiku's Tracker add-on, "beezer --create" here),
// in their folder; without files the window waits for files dropped on it.

#include <Directory.h>
#include <Entry.h>

#include <ngui/AppDefs.h>
#include <ngui/Application.h>
#include <ngui/Looper.h>
#include <ngui/Menu.h>
#include <ngui/MenuField.h>
#include <ngui/MenuItem.h>
#include <ngui/Message.h>
#include <ngui/TextControl.h>
#include <ngui/test/Driver.h>
#include <ngui/test/GTest.h>

#include <gtest/gtest.h>

#include <stdio.h>
#include <stdlib.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "AddOnWindow.h"
#include "AppConstants.h"
#include "Beezer.h"
#include "BeezerStringView.h"
#include "LangStrings.h"
#include "MsgConstants.h"
#include "Preferences.h"
#include "PrefsFields.h"
#include "Shared.h"
#include "UiTest.h"
#include "../HaikuKits/TempDirectory.h"


namespace {


using namespace ngui;
using namespace ngui::test;
using beezer_test::RecordingApp;
using beezer_test::UiEnvironment;


std::string
Shell(const std::string& command)
{
	std::string output;
	if (FILE* pipe = popen((command + " 2>&1").c_str(), "r")) {
		char buffer[256];
		while (fgets(buffer, sizeof(buffer), pipe) != nullptr)
			output += buffer;
		pclose(pipe);
	}
	return output;
}


bool
HasZip()
{
	return Shell("command -v zip && command -v unzip").find("unzip") != std::string::npos;
}


class AddOnWindowTest : public testing::Test {
protected:
	void SetUp() override
	{
		if (!HasZip())
			GTEST_SKIP() << "zip and unzip are missing";

		for (Preferences* prefs : {&_prefs_state, &_prefs_windows, &_prefs_extract, &_prefs_add,
				&_prefs_paths, &_prefs_misc, &_prefs_interface}) {
			prefs->MakeEmpty();
		}
		(void)_prefs_misc.SetString(kPfDefaultArk, "zip");
		ASSERT_EQ(create_directory(fTemp.Child("settings").c_str(), 0755), B_OK);
		SetSettingsDirectory(fTemp.Child("settings").c_str());

		ASSERT_EQ(create_directory(fTemp.Child("source/a").c_str(), 0755), B_OK);
		ASSERT_EQ(create_directory(fTemp.Child("source/b").c_str(), 0755), B_OK);
		std::ofstream(fTemp.Child("source/one.txt")) << "one\n";
		std::ofstream(fTemp.Child("source/two.txt")) << "two\n";
		std::ofstream(fTemp.Child("source/a/three.txt")) << "three\n";
		std::ofstream(fTemp.Child("source/b/four.txt")) << "four\n";
	}

	void TearDown() override
	{
		if (fWindow.IsValid()) {
			(void)fMessenger.SendMessage(kQuitRequested);
			(void)beezer_test::WaitUntilClosed(fWindow);
		}
		SetSettingsDirectory(NULL);
	}

	void Open(const std::vector<std::string>& paths)
	{
		auto window = std::make_unique<AddOnWindow>(paths);
		window->Show();
		fMessenger = *BLooper::Run(std::move(window));
		fWindow = fDriver.Window(str(S_TA_TITLE));
		ASSERT_TRUE(fWindow.IsValid());
	}

	bool WaitFor(const std::function<bool()>& condition)
	{
		for (int i = 0; i < 1000; i++) {
			(void)fDriver.WaitForIdle();
			if (condition())
				return true;
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		return false;
	}

	std::string FileName()
	{
		std::string name;
		(void)fWindow.Find("AddOnWindow:fileName").With<BTextControl>([&name](BTextControl& control) {
			name = std::string(control.Text());
			return true;
		});
		return name;
	}

	void SetFileName(const std::string& name)
	{
		(void)fWindow.Find("AddOnWindow:fileName").With<BTextControl>([&name](BTextControl& control) {
			control.SetText(name);
			return true;
		});
		ASSERT_TRUE(fMessenger.SendMessage(M_FILENAME_CHANGED).has_value());
		(void)fDriver.WaitForIdle();
	}

	std::string Status()
	{
		std::string text;
		(void)fWindow.Find("AddOnWindow:StatusStr").With<BeezerStringView>([&text](BeezerStringView& view) {
			text = view.Text();
			return true;
		});
		return text;
	}

	// Creates the archive and waits until the window is gone.
	void Create()
	{
		ASSERT_TRUE(fDriver.Click(fWindow.Find("AddOnWindow:CreateBtn")).has_value());
		ASSERT_TRUE(beezer_test::WaitUntilClosed(fWindow)) << Status();
	}

	UiEnvironment fEnvironment;
	RecordingApp fApp;
	Driver fDriver{fApp};
	TempDirectory fTemp;
	BMessenger fMessenger;
	WindowRef fWindow;
};


TEST_F(AddOnWindowTest, CreatesAnArchiveOfTheFilesInTheirFolder)
{
	Open({fTemp.Child("source/one.txt"), fTemp.Child("source/two.txt")});
	EXPECT_EQ(FileName(), fTemp.Child("source/Archive.zip"));
	EXPECT_EQ(Status(), str(S_TA_READY));

	// the window, with a name that is the same everywhere
	SetFileName("/Archive.zip");
	EXPECT_IMAGE_SNAPSHOT(fWindow, "AddOnWindow", beezer_test::WindowSnapshot());
	SetFileName(fTemp.Child("source/Archive.zip"));

	Create();
	const std::string listing = Shell("unzip -Z1 '" + fTemp.Child("source/Archive.zip") + "'");
	EXPECT_EQ(listing, "one.txt\ntwo.txt\n");
	EXPECT_EQ(Shell("unzip -p '" + fTemp.Child("source/Archive.zip") + "' two.txt"), "two\n");
	std::vector<uint32> commands = fApp.Commands();
	EXPECT_NE(std::find(commands.begin(), commands.end(), (uint32)M_CLOSE_ADDON), commands.end());
}


TEST_F(AddOnWindowTest, AddsFilesOfSeveralFoldersBelowTheirCommonFolder)
{
	Open({fTemp.Child("source/a/three.txt"), fTemp.Child("source/b/four.txt")});
	EXPECT_EQ(FileName(), fTemp.Child("source/Archive.zip"));

	Create();
	const std::string listing = Shell("unzip -Z1 '" + fTemp.Child("source/Archive.zip") + "'");
	EXPECT_NE(listing.find("a/three.txt"), std::string::npos) << listing;
	EXPECT_NE(listing.find("b/four.txt"), std::string::npos) << listing;
}


TEST_F(AddOnWindowTest, NamesTheArchiveOfOneFileAfterItAndItsType)
{
	Open({fTemp.Child("source/one.txt")});
	EXPECT_EQ(FileName(), fTemp.Child("source/one.txt.zip"));

	// another type replaces the extension
	(void)fWindow.Find("AddOnWindow:ArkTypeField").With<BMenuField>([](BMenuField& field) {
		BMenuItem* tar = field.Menu()->FindItem("tar");
		if (tar == nullptr)
			return false;
		tar->SetMarked(true);
		return true;
	});
	BMessage tar(M_ARK_TYPE_SELECTED);
	(void)tar.AddString(kText, ".tar");
	ASSERT_TRUE(fMessenger.SendMessage(tar).has_value());
	ASSERT_TRUE(WaitFor([this]() { return FileName() == fTemp.Child("source/one.txt.tar"); })) << FileName();
}


TEST_F(AddOnWindowTest, TellsOfAMissingFolderAndAnArchiveToBeOverwritten)
{
	Open({fTemp.Child("source/one.txt")});
	ASSERT_TRUE(fWindow.Find("AddOnWindow:CreateBtn").IsEnabled());

	SetFileName(fTemp.Child("missing/one.zip"));
	EXPECT_EQ(Status(), str(S_TA_DIR_MISSING));
	EXPECT_FALSE(fWindow.Find("AddOnWindow:CreateBtn").IsEnabled());

	std::ofstream(fTemp.Child("source/old.zip")) << "old";
	SetFileName(fTemp.Child("source/old.zip"));
	EXPECT_EQ(Status(), str(S_TA_OVERWRITE));
	EXPECT_TRUE(fWindow.Find("AddOnWindow:CreateBtn").IsEnabled());

	// the old file goes, the archive takes its place
	Create();
	EXPECT_EQ(Shell("unzip -Z1 '" + fTemp.Child("source/old.zip") + "'"), "one.txt\n");
}


TEST_F(AddOnWindowTest, WaitsForDroppedFiles)
{
	Open({});
	EXPECT_EQ(Status(), str(S_TA_NOT_READY));
	EXPECT_FALSE(fWindow.Find("AddOnWindow:CreateBtn").IsEnabled());
	EXPECT_IMAGE_SNAPSHOT(fWindow, "AddOnWindowWaiting", beezer_test::WindowSnapshot());

	// files from the file manager, dropped on the window
	auto event = [&](uint32 what, const char* path = nullptr) {
		BMessage message(what);
		(void)message.AddPoint("where", gfx::Point{100, 40});
		if (path != nullptr)
			(void)message.AddString("path", path);
		ASSERT_TRUE(fMessenger.SendMessage(message).has_value());
	};
	event(kDropBegin);
	event(kDropPosition);
	event(kDropFile, fTemp.Child("source/two.txt").c_str());
	event(kDropComplete);
	ASSERT_TRUE(WaitFor([this]() { return FileName() == fTemp.Child("source/two.txt.zip"); })) << FileName();
	EXPECT_EQ(Status(), str(S_TA_READY));

	Create();
	EXPECT_EQ(Shell("unzip -Z1 '" + fTemp.Child("source/two.txt.zip") + "'"), "two.txt\n");
}


TEST(BeezerAppArgumentsTest, CreateOpensQuickCreateAndQuitsWithIt)
{
	if (!HasZip())
		GTEST_SKIP() << "zip and unzip are missing";

	TempDirectory temp;
	ASSERT_EQ(create_directory(temp.Child("config").c_str(), 0755), B_OK);
	setenv("XDG_CONFIG_HOME", temp.Child("config").c_str(), 1);
	std::ofstream(temp.Child("one.txt")) << "one\n";
	beezer_test::SetUpNewGui();
	{
		// "beezer --create one.txt"
		std::string program = "beezer", create = "--create", file = temp.Child("one.txt");
		char* argv[] = {program.data(), create.data(), file.data()};
		Beezer app(3, argv);
		(void)_prefs_misc.SetString(kPfDefaultArk, "zip");
		Driver driver(app);
		(void)driver.WaitForIdle();

		WindowRef window = driver.Window(str(S_TA_TITLE));
		ASSERT_TRUE(window.IsValid());
		EXPECT_FALSE(driver.Window(K_APP_TITLE).IsValid()) << "no startup window";

		// closing it quits the application
		ASSERT_TRUE(driver.Click(window.Find("AddOnWindow:CreateBtn")).has_value());
		EXPECT_TRUE(beezer_test::WaitUntilClosed(window));
		bool quit = false;
		for (int i = 0; i < 500 && !quit; i++) {
			quit = !AppMessenger().IsValid();
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		EXPECT_TRUE(BEntry(temp.Child("one.txt.zip").c_str()).Exists());
	}
	unsetenv("XDG_CONFIG_HOME");
}


TEST(BeezerAppArgumentsTest, OpensEveryArchiveNamed)
{
	if (!HasZip())
		GTEST_SKIP() << "zip and unzip are missing";

	TempDirectory temp;
	ASSERT_EQ(create_directory(temp.Child("config").c_str(), 0755), B_OK);
	setenv("XDG_CONFIG_HOME", temp.Child("config").c_str(), 1);
	std::ofstream(temp.Child("one.txt")) << "one\n";
	Shell("cd '" + temp.Path() + "' && zip -q first.zip one.txt && zip -q second.zip one.txt");
	beezer_test::SetUpNewGui();
	{
		std::string program = "beezer", first = temp.Child("first.zip"), second = temp.Child("second.zip");
		char* argv[] = {program.data(), first.data(), second.data()};
		Beezer app(3, argv);
		Driver driver(app);
		(void)driver.WaitForIdle();
		EXPECT_EQ(app.CountMainWindows(), 2) << "the first argument is an archive, not the program";

		WindowRef firstWindow = driver.Window("first.zip");
		WindowRef secondWindow = driver.Window("second.zip");
		EXPECT_FALSE(driver.Window(K_APP_TITLE).IsValid()) << "no startup window";
		ASSERT_TRUE(AppMessenger().SendMessage(kQuitRequested).has_value());
		EXPECT_TRUE(beezer_test::WaitUntilClosed(firstWindow));
		EXPECT_TRUE(beezer_test::WaitUntilClosed(secondWindow));
	}
	unsetenv("XDG_CONFIG_HOME");
}


} // namespace
