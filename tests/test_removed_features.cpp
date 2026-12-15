#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace
{
int g_failures = 0;

std::string ReadFile(const char* path)
{
	std::ifstream file(path);
	if (!file)
	{
		std::cerr << "Unable to read " << path << '\n';
		++g_failures;
		return {};
	}

	return std::string((std::istreambuf_iterator<char>(file)),
		std::istreambuf_iterator<char>());
}

void RequireContains(const std::string& text, const std::string& expected,
	const char* message)
{
	if (text.find(expected) == std::string::npos)
	{
		std::cerr << message << '\n';
		++g_failures;
	}
}

void RequireMissing(const std::string& text, const std::string& forbidden,
	const char* message)
{
	if (text.find(forbidden) != std::string::npos)
	{
		std::cerr << message << '\n';
		++g_failures;
	}
}

void RequireFileMissing(const char* path, const char* message)
{
	if (std::filesystem::exists(path))
	{
		std::cerr << message << '\n';
		++g_failures;
	}
}
}

int main()
{
	const std::string actions = ReadFile("src/ActionEnums.cpp");
	const std::string actionStart = "bool ActionEnums::UserConfigurable";
	const size_t actionBegin = actions.find(actionStart);
	const size_t actionEnd = actions.find("bool ActionEnums::ToolTipAction", actionBegin);
	if (actionBegin == std::string::npos || actionEnd == std::string::npos)
	{
		std::cerr << "UserConfigurable function boundaries not found\n";
		return 1;
	}

	const std::string userConfigurable = actions.substr(actionBegin, actionEnd - actionBegin);
	RequireContains(userConfigurable, "case ActionEnums::EXPORT_TO_QR_CODE:",
		"Removed QR action must not be user-configurable");
	RequireContains(userConfigurable, "case ActionEnums::PASTE_SCRIPT:",
		"Removed script action must not be user-configurable");

	const std::string friends = ReadFile("src/OptionFriends.cpp");
	const std::string options = ReadFile("src/Options.cpp");
	const std::string optionsHeader = ReadFile("src/Options.h");
	const std::string friendDetails = ReadFile("src/FriendDetails.h");
	const std::string friendDetailsCpp = ReadFile("src/FriendDetails.cpp");
	const std::string resource = ReadFile("CP_Main.rc");
	const std::string resourceIds = ReadFile("resource.h");
	const std::string actionEnums = ReadFile("src/ActionEnums.h");
	const std::string sharedClip = ReadFile("Shared/IClip.h");
	const std::string gitignore = ReadFile(".gitignore");
	RequireContains(actionEnums, "EXPORT_TO_QR_CODE, // Retired;",
		"Removed QR enum slot must remain to preserve shortcut IDs");
	RequireContains(actionEnums, "PASTE_SCRIPT, // Retired;",
		"Removed script enum slot must remain to preserve shortcut IDs");
	const std::string descriptionStart = "CString ActionEnums::EnumDescription";
	const size_t descriptionBegin = actions.find(descriptionStart);
	const size_t descriptionEnd = actions.find("int ActionEnums::GetDefaultShortCutKeyA", descriptionBegin);
	if (descriptionBegin == std::string::npos || descriptionEnd == std::string::npos)
	{
		std::cerr << "EnumDescription function boundaries not found\n";
		++g_failures;
	}
	else
	{
		RequireMissing(actions.substr(descriptionBegin, descriptionEnd - descriptionBegin),
			"Export To QR Code", "Removed QR action must not have a shortcut description");
	}
	RequireMissing(resourceIds, "ID_MENU_VIEWASQRCODE",
		"Removed QR menu resource ID must not remain");
	RequireMissing(resource, "ID_MENU_VIEWASQRCODE",
		"Removed QR menu command must not remain in resources");
	RequireMissing(friends, "Send_All_Copies",
		"Removed auto-send option must not remain in the friends UI");
	RequireMissing(friends, "bSendAll",
		"Removed auto-send state must not remain in the friends UI");
	RequireContains(friends, "GetItemText(i, 1)",
		"Friend IP must remain in the first data column");
	RequireContains(friends, "GetItemText(i, 2)",
		"Friend description must remain in the second data column");
	RequireMissing(options, "sendclient_autosend_",
		"Removed auto-send setting must not be persisted");
	RequireMissing(optionsHeader, "bSendAll",
		"Removed auto-send state must not remain in the options model");
	RequireMissing(options, "GetClientSendCount",
		"Removed auto-send count must not remain in options");
	RequireFileMissing("Shared/IAddinExports.h",
		"Removed add-in export declarations must not remain");
	RequireFileMissing("Shared/DittoDefines.h",
		"Removed add-in definitions header must not remain");
	RequireMissing(sharedClip, "DittoDefines.h",
		"Clip interfaces must no longer depend on removed add-in definitions");
	RequireMissing(gitignore, "/Addins/DittoUtil/",
		"Removed add-in build output ignore paths must not remain");
	RequireMissing(friendDetails, "m_checkSendAll",
		"Removed auto-send state must not remain in friend details");
	RequireMissing(friendDetailsCpp, "IDC_CHECK_SEND_ALL",
		"Removed auto-send control must not remain in friend details code");
	RequireMissing(resource, "IDC_CHECK_SEND_ALL",
		"Removed auto-send control must not remain in resources");
	RequireMissing(resourceIds, "IDC_CHECK_SEND_ALL",
		"Removed auto-send control ID must not remain in resources");
	RequireContains(friends, "GetString(\"IP_Name\", \"IP/Name\")",
		"Friend IP column must remain available");
	RequireContains(friends, "GetString(\"Descriptions\", \"Descriptions\")",
		"Friend description column must remain available");

	for (const auto& entry : std::filesystem::directory_iterator("Debug/Language"))
	{
		if (entry.path().extension() != ".xml")
			continue;

		const std::string language = ReadFile(entry.path().string().c_str());
		RequireMissing(language, "View as QRCode", "Removed QR menu text remains localized");
		RequireMissing(language, "Export To QR Code", "Removed QR shortcut text remains localized");
		RequireMissing(language, "Send All Copies", "Removed auto-send text remains localized");
		RequireMissing(language, "If Send All Copies is selected",
			"Removed auto-send explanation remains localized");
	}

	return g_failures == 0 ? 0 : 1;
}
