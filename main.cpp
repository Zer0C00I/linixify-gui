#define NOMINMAX
#define _CRT_SECURE_NO_WARNINGS
#include "resource.h"
#include <iostream>
#include <Windows.h>
#include <fstream>
#include <tinyxml2.h>
#include <vector>
#include <string>
#include <wininet.h>
#include <sstream>
#include <shlobj.h>
#include <Wbemidl.h>
#include <Shlwapi.h>
#include <curl/curl.h>
#include "SystemFunctions.hpp"
#include <comdef.h>
#include <Wbemidl.h>
// Dialog procedure

struct Download {
	std::string name;
	std::string url;
};
std::string hostname, username, password, fullusername;
int selectedIndex = -1;
std::vector<Download> downloads;

bool SysTypeCheck() {
	std::wstring command = L"BCDEdit.exe";
	std::string bcdeditOutput = ExecuteCommand(command.c_str());

	bool containsUEFI = (bcdeditOutput.find("efi") != std::string::npos) ||
		(bcdeditOutput.find("efi") != std::string::npos);

	return containsUEFI;
}

std::string extractFilename(const std::string& link) {
	size_t found = link.find_last_of("/\\");
	if (found != std::string::npos) {
		std::string filename = link.substr(found + 1);

		size_t dotPos = filename.find_last_of(".");
		if (dotPos != std::string::npos) {
			return filename.substr(0, dotPos);
		}
		return filename;
	}
	return "";
}

std::wstring GetDownloadsFolderPath() {
	PWSTR path = nullptr;
	std::wstring downloadsPath;

	HMODULE shell32 = LoadLibrary(TEXT("shell32.dll"));
	//win vista and newer method to get path
	if (shell32 != nullptr) {
		auto pSHGetKnownFolderPath = reinterpret_cast<HRESULT(WINAPI*)(REFKNOWNFOLDERID, DWORD, HANDLE, PWSTR*)>(
			GetProcAddress(shell32, "SHGetKnownFolderPath"));

		if (pSHGetKnownFolderPath != nullptr) {
			// SHGetKnownFolderPath is available
			if (pSHGetKnownFolderPath(FOLDERID_Downloads, 0, NULL, &path) == S_OK) {
				downloadsPath = path;
				CoTaskMemFree(path);
			}
		}

		FreeLibrary(shell32);
	}

	//win xp get path to downloads
	WCHAR szPath[MAX_PATH];
	if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, 0, szPath))) {
		downloadsPath = szPath;
		downloadsPath += L"\\Downloads";
		FreeLibrary(shell32);
	}

	return downloadsPath;
}

bool parse(std::vector<Download>& downloads)
{
	tinyxml2::XMLDocument doc;
	if (doc.LoadFile("files\\distros.xml") == tinyxml2::XML_SUCCESS) {
		tinyxml2::XMLElement* root = doc.FirstChildElement("Distros");
		if (root) {
			for (tinyxml2::XMLElement* downloadElement = root->FirstChildElement("Link"); downloadElement; downloadElement = downloadElement->NextSiblingElement("Link")) {
				Download download;
				tinyxml2::XMLElement* nameElement = downloadElement->FirstChildElement("Name");
				if (nameElement) {
					download.name = nameElement->GetText();
				}

				tinyxml2::XMLElement* urlElement = downloadElement->FirstChildElement("URL");
				if (urlElement) {
					download.url = urlElement->GetText();
				}

				downloads.push_back(download);
			}
			return true;
		}
		else {
			MessageBox(NULL, "Root element not found in distro.xml", "Error", MB_OK);
			return false;
		}
	}
	else {
		MessageBox(NULL, "Failed to load distro.xml file", "Error", MB_OK);
		return false;
	}
}

std::string getGrubPath(const std::string& filename) {
	size_t colonPos = filename.find(':');
	if (colonPos == std::string::npos) {
		return "";
	}

	std::string pathAfterColon = filename.substr(colonPos + 1);

	for (size_t i = 0; i < pathAfterColon.length(); ++i) {
		if (pathAfterColon[i] == '\\') {
			pathAfterColon[i] = '/';
		}
	}

	return pathAfterColon;
}

bool setGrubVarCfg(const std::string& isoGrubPath) {
	std::ofstream outputFile("C:\\grubboot\\grub\\grub.var.cfg");
	if (!outputFile) {
		std::cerr << "Failed to open file: grub.var.cfg" << std::endl;
		return false;
	}

	outputFile << "set iso_path='" << isoGrubPath << "'\n";
	outputFile.close();

	if (outputFile.fail()) {
		std::cerr << "Error occurred while writing to file." << std::endl;
		return false;
	}

	return true;
}

void installGrub(bool uefi, std::wstring downloadsPath, std::string isoname)
{
	std::wstring programdata = GetProgramDataPath();
	std::string programdata_s(programdata.begin(), programdata.end());
	std::string extractpath = programdata_s + "\\linixify";
	std::string grub_ver = "\\grub-2.06-for-windows\\";
	std::string iso_path = std::string(downloadsPath.begin(), downloadsPath.end()) + "\\" + isoname + ".iso";
	std::string grub_iso = getGrubPath(iso_path);
	if (uefi)
	{
		std::cout << "\nUEFI installation" << std::endl;
		bool secureboot = false;

		secureboot = isSecureBoot();

		std::wstring efiVolume = L"S:\\";

		DWORD attributes = ::GetFileAttributesW(efiVolume.c_str());
		if (attributes != INVALID_FILE_ATTRIBUTES && attributes & FILE_ATTRIBUTE_DIRECTORY) {
			std::wcout << L"Volume " << efiVolume << L" already exists." << std::endl;

			std::wstring efiPath = efiVolume + L"\\EFI\\";
			attributes = ::GetFileAttributesW(efiPath.c_str());
			if (!(attributes != INVALID_FILE_ATTRIBUTES && attributes & FILE_ATTRIBUTE_DIRECTORY)) {
				std::wcout << L"Volume " << efiVolume << L" does not contain EFI files." << std::endl;
				exit(-1);
			}
		}
		else {
			std::wstring command = L"mountvol " + efiVolume + L" /s";
			int result = std::system(reinterpret_cast<const char*>(command.c_str()));
			if (result == 0) {
				std::wcout << L"Volume mounted successfully: " << efiVolume << std::endl;
			}
			else {
				std::wcerr << L"Failed to mount volume " << efiVolume << std::endl;
			}
		}
		std::string grub_dir = "files\\grub.zip";
		extract(grub_dir.c_str(), extractpath.c_str());
		char command[512];
		sprintf(command, "%s%sgrub-install.exe --no-nvram --boot-directory=S:\\boot --efi-directory=S:\\ --target=x86_64-efi", extractpath.c_str(), grub_ver.c_str());

		if (!secureboot) {
			if (!copyFile("files\\shimx64.efi", "S:\\EFI\\grub\\shimx64.efi")) {
				std::cerr << "Failed to copy shimx64.efi file." << std::endl;
			}
		}

		std::string grubPath = std::string(efiVolume.begin(), efiVolume.end()) + "\\EFI\\grub";
		std::string grubCfg = grubPath + "\\grub.cfg";
		std::string grubOrigCfg = grubPath + "\\grub.orig.cfg";
		if (!moveFile(grubCfg, grubOrigCfg)) {
			std::cerr << "Failed to move grub.cfg file." << std::endl;
		}

		if (!copyFile("files\\grub_uefi.cfg", grubCfg)) {
			std::cerr << "Failed to copy grub_uefi.cfg file." << std::endl;
		}

		if (!setGrubVarCfg(grub_iso)) {
			std::cerr << "Failed to write to file grub.var.cfg " << std::endl;
		}
	}
	else
	{
		std::cout << "\nBIOS installation" << std::endl;

		std::string grub_dir = "files\\grub.zip";
		extract(grub_dir.c_str(), extractpath.c_str());
		int diskNumber = GetTypePhysicalDiskid();
		char command[512];
		sprintf(command, "%s%sgrub-install.exe --target=i386-pc --recheck --force --no-floppy --boot-directory=C:\\grubboot \\\\.\\PHYSICALDRIVE%d", extractpath.c_str(), grub_ver.c_str(), diskNumber);
		system(command);

		if (!copyFile("files\\grub_bios.cfg", "C:\\grubboot\\grub\\grub.cfg")) {
			std::cerr << "Failed to copy grub_bios.cfg file." << std::endl;
		}
		if (!setGrubVarCfg(grub_iso)) {
			std::cerr << "Failed to write to file grub.var.cfg " << std::endl;
		}
	}
}

int ExpandPreseed(bool uefi, std::string username, std::string password, std::string fullName, std::string computerName, std::string disk, std::string linuxlocalecode, std::string languagecode, std::string countrycode, std::wstring timezonetmp, int userInstallType) {
	if (uefi) {
		std::ifstream templateFile("files\\preseed_uefi.cfg");
		if (!templateFile.is_open()) {
			std::cerr << "Error opening template file." << std::endl;
			return 1;
		}

		std::ostringstream buffer;
		buffer << templateFile.rdbuf();
		std::string preseedContent = buffer.str();

		std::string timezone(timezonetmp.begin(), timezonetmp.end());
		if (userInstallType == 1) {
			replacePlaceholder(preseedContent, "$dualbootflag", "");
			replacePlaceholder(preseedContent, "$fullbootflag1", "d-i partman-auto/init_automatically_partition select Guided - use entire disk");
			replacePlaceholder(preseedContent, "$fullbootflag2", "d-i partman-auto/method string regular");
			replacePlaceholder(preseedContent, "$custombootflag1", "d-i partman-partitioning/confirm_write_new_label boolean true");
			replacePlaceholder(preseedContent, "$custombootflag2", "d-i partman / choose_partition select finish");
			replacePlaceholder(preseedContent, "$custombootflag3", "d-i partman/confirm boolean true");
			replacePlaceholder(preseedContent, "$custombootflag4", "d-i partman/confirm_nooverwrite boolean true");
		}
		if (userInstallType == 2) {
			replacePlaceholder(preseedContent, "$dualbootflag", "d-i partman-auto/init_automatically_partition select biggest_free");
			replacePlaceholder(preseedContent, "$fullbootflag1", "");
			replacePlaceholder(preseedContent, "$fullbootflag2", "");
			replacePlaceholder(preseedContent, "$custombootflag1", "");
			replacePlaceholder(preseedContent, "$custombootflag2", "");
			replacePlaceholder(preseedContent, "$custombootflag3", "");
			replacePlaceholder(preseedContent, "$custombootflag4", "");
		}
		if (userInstallType == 3) {
			replacePlaceholder(preseedContent, "$dualbootflag", "");
			replacePlaceholder(preseedContent, "$fullbootflag1", "");
			replacePlaceholder(preseedContent, "$fullbootflag2", "");
			replacePlaceholder(preseedContent, "$custombootflag1", "d-i partman-partitioning/confirm_write_new_label boolean true");
			replacePlaceholder(preseedContent, "$custombootflag2", "d-i partman / choose_partition select finish");
			replacePlaceholder(preseedContent, "$custombootflag3", "d-i partman / choose_partition select finish");
			replacePlaceholder(preseedContent, "$custombootflag4", "d-i partman/confirm_nooverwrite boolean true");
		}

		replacePlaceholder(preseedContent, "$fullname", fullName);
		replacePlaceholder(preseedContent, "$username", username);
		replacePlaceholder(preseedContent, "$password", password);
		replacePlaceholder(preseedContent, "$hostname", computerName);
		replacePlaceholder(preseedContent, "$disk", disk);
		replacePlaceholder(preseedContent, "$locale", linuxlocalecode);
		replacePlaceholder(preseedContent, "$language", languagecode);
		replacePlaceholder(preseedContent, "$country", countrycode);
		replacePlaceholder(preseedContent, "$time", timezone);
		replacePlaceholder(preseedContent, "$utc", "true");
		std::wstring ProgramData = GetProgramDataPath();
		std::string ProgramDataStr(ProgramData.begin(), ProgramData.end());
		std::string PreseedPath = ProgramDataStr + "\\linixify\\preseed.cfg";

		std::ofstream outputFile(PreseedPath);
		if (!outputFile.is_open()) {
			std::cerr << "Error creating output file." << std::endl;
			return 1;
		}

		outputFile << preseedContent;
		std::cout << "preseed.cfg file has been generated successfully." << std::endl;

		return 0;
	}
	else {
		std::ifstream templateFile("files\\preseed_bios.cfg");
		if (!templateFile.is_open()) {
			std::cerr << "Error opening template file." << std::endl;
			return 1;
		}

		std::ostringstream buffer;
		buffer << templateFile.rdbuf();
		std::string preseedContent = buffer.str();

		std::string timezone(timezonetmp.begin(), timezonetmp.end());
		if (userInstallType == 1) {
			replacePlaceholder(preseedContent, "$dualbootflag", "");
			replacePlaceholder(preseedContent, "$fullbootflag1", "d-i partman-auto/init_automatically_partition select Guided - use entire disk");
			replacePlaceholder(preseedContent, "$fullbootflag2", "d-i partman-auto/method string regular");
			replacePlaceholder(preseedContent, "$custombootflag1", "d-i partman-partitioning/confirm_write_new_label boolean true");
			replacePlaceholder(preseedContent, "$custombootflag2", "d-i partman / choose_partition select finish");
			replacePlaceholder(preseedContent, "$custombootflag3", "d-i partman/confirm boolean true");
			replacePlaceholder(preseedContent, "$custombootflag4", "d-i partman/confirm_nooverwrite boolean true");
		}
		if (userInstallType == 2) {
			replacePlaceholder(preseedContent, "$dualbootflag", "d-i partman-auto/init_automatically_partition select biggest_free");
			replacePlaceholder(preseedContent, "$fullbootflag1", "");
			replacePlaceholder(preseedContent, "$fullbootflag2", "");
			replacePlaceholder(preseedContent, "$custombootflag1", "");
			replacePlaceholder(preseedContent, "$custombootflag2", "");
			replacePlaceholder(preseedContent, "$custombootflag3", "");
			replacePlaceholder(preseedContent, "$custombootflag4", "");
		}
		if (userInstallType == 3) {
			replacePlaceholder(preseedContent, "$dualbootflag", "");
			replacePlaceholder(preseedContent, "$fullbootflag1", "");
			replacePlaceholder(preseedContent, "$fullbootflag2", "");
			replacePlaceholder(preseedContent, "$custombootflag1", "d-i partman-partitioning/confirm_write_new_label boolean true");
			replacePlaceholder(preseedContent, "$custombootflag2", "d-i partman / choose_partition select finish");
			replacePlaceholder(preseedContent, "$custombootflag3", "d-i partman / choose_partition select finish");
			replacePlaceholder(preseedContent, "$custombootflag4", "d-i partman/confirm_nooverwrite boolean true");
		}

		replacePlaceholder(preseedContent, "$fullname", fullName);
		replacePlaceholder(preseedContent, "$username", username);
		replacePlaceholder(preseedContent, "$password", password);
		replacePlaceholder(preseedContent, "$hostname", computerName);
		replacePlaceholder(preseedContent, "$disk", disk);
		replacePlaceholder(preseedContent, "$locale", linuxlocalecode);
		replacePlaceholder(preseedContent, "$language", languagecode);
		replacePlaceholder(preseedContent, "$country", countrycode);
		replacePlaceholder(preseedContent, "$time", timezone);
		replacePlaceholder(preseedContent, "$utc", "true");
		std::wstring ProgramData = GetProgramDataPath();
		std::string ProgramDataStr(ProgramData.begin(), ProgramData.end());
		std::string PreseedPath = ProgramDataStr + "\\linixify\\preseed.cfg";

		std::ofstream outputFile(PreseedPath);
		if (!outputFile.is_open()) {
			std::cerr << "Error creating output file." << std::endl;
			return 1;
		}

		outputFile << preseedContent;
		std::cout << "preseed.cfg file has been generated successfully." << std::endl;

		return 0;
	}
}

bool checks() {
	if (!isCharging()) {
		std::cout << "It is too risky to use Linixify while on battery." << std::endl;
		return false;
	}
	if (!IsUserAnAdmin()) {
		std::cout << "Must be an Administrator to run Linixify" << std::endl;
		return false;
	}
	if (!isCpuX64Supported()) {
		std::cout << "The CPU architecture does not support x64 (64-bit)." << std::endl;
		return false;
	}
	if (isWindowsUpdateRebootPending()) {
		std::cout << "A Windows Update is in progress. You should quit and try again later." << std::endl;
		return false;
	}
	return true;
}

std::string GetTextFromEdit(HWND hEdit) {
	int length = GetWindowTextLength(hEdit);
	if (length == 0) {
		return ""; 
	}
	std::vector<char> buffer(length + 1); 
	GetWindowText(hEdit, buffer.data(), length + 1);
	return std::string(buffer.data());
}


INT_PTR CALLBACK DialogProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	HWND hComboBox = GetDlgItem(hwndDlg, IDC_COMBO1);
	HWND hContinueButton = GetDlgItem(hwndDlg, IDC_CONTINUE);
	HWND hCheckBox = GetDlgItem(hwndDlg, IDC_CHECK1);
	HWND hedit_username = GetDlgItem(hwndDlg, IDC_USERNAME);
	HWND hedit_password = GetDlgItem(hwndDlg, IDC_PASSWORD);
	HWND hedit_fullusername = GetDlgItem(hwndDlg, IDC_FULLUSER);
	HWND hedit_hostname = GetDlgItem(hwndDlg, IDC_HOSTNAME);


	std::regex hostnamePattern("^[a-z0-9]+(([a-z0-9-])*[a-z0-9]+)*$");
	std::regex usernamePattern("^[a-z][-a-z0-9]*$");


	switch (uMsg) {
		case WM_INITDIALOG: {
			SetWindowText(hwndDlg, "Linixify");
			HICON hIconSmall = LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(IDI_ICON1));
			SendMessage(hwndDlg, WM_SETICON, ICON_SMALL, (LPARAM)hIconSmall); 
			for (const auto& download : downloads) {
				int index = SendMessage(hComboBox, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(download.name.c_str()));
				if (index == CB_ERR) {
					MessageBox(NULL, "Failed to add item to combo box", "Error", MB_OK);
					return FALSE;
				}
			}
			SendMessage(hComboBox, CB_SETCURSEL, 1, 0);
			return TRUE;
		}
		case WM_COMMAND: {
			switch (LOWORD(wParam)) {
				case IDQUIT: {
					EndDialog(hwndDlg, LOWORD(wParam));
					exit(-1);
				}
				case IDC_CONTINUE: {
					username = GetTextFromEdit(hedit_username);
					password = GetTextFromEdit(hedit_password);
					fullusername = GetTextFromEdit(hedit_fullusername);
					hostname = GetTextFromEdit(hedit_hostname);

					if (username.empty() || password.empty() || fullusername.empty() || hostname.empty()) {
						MessageBox(NULL, "At least one field is empty. Please fill in all fields.", "Error", MB_OK | MB_ICONERROR);
						break;
					}
					std::cout << "Hostname: " << hostname << std::endl;
					if (!std::regex_match(hostname, hostnamePattern)) {
						MessageBox(NULL, "Invalid hostname. Please enter a valid hostname.", "Error", MB_OK | MB_ICONERROR);
						break;
					}
					if (!std::regex_match(username, usernamePattern)) {
						MessageBox(NULL, "Invalid username. Please enter a valid username.", "Error", MB_OK | MB_ICONERROR);
						break;
					}
					EndDialog(hwndDlg, LOWORD(wParam));
					break;
				}
				case IDC_BUTTON1: {
					selectedIndex = SendMessage(hComboBox, CB_GETCURSEL, 0, 0);
					std::string message = "Selected index: " + std::to_string(selectedIndex);
					MessageBox(NULL, message.c_str(), "Selected Index", MB_OK | MB_ICONINFORMATION);
					return TRUE;
				}
				case IDC_CHECK1: {
					BOOL isChecked = SendMessage(hCheckBox, BM_GETCHECK, 0, 0);
					EnableWindow(hContinueButton, isChecked == BST_CHECKED);
					return TRUE;
				}
			}
			break;
	}
		case WM_CLOSE: {
			EndDialog(hwndDlg, 0);
			exit(-1);
		}
	}

	return FALSE;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
	/*if (!checks()) {
		exit(-1);
	}*/
	bool uefi = false;
	

	std::string disktype = GetTypeDiskDevice();
	std::string linuxlocalecode = formatWindowsCode("locale");
	std::string languagecode = formatWindowsCode("lang");
	std::string countrycode = formatWindowsCode("country");
	std::wstring timezone = getLinuxTimeZone();
	//turnOffHibernationAndFastStart();
	uefi = SysTypeCheck();
	std::wstring downloadsPath = GetDownloadsFolderPath();
	if (!parse(downloads)) {
		return -1;
	}
	DialogBox(hInstance, MAKEINTRESOURCE(IDD_DIALOG1), NULL, DialogProc);
	//std::string message = "Selected index: " + std::to_string(selectedIndex);
	//MessageBox(NULL, username.c_str(), "Selected Index", MB_OK | MB_ICONINFORMATION);
	std::string isoname = extractFilename(downloads[selectedIndex].url);

	return 0;
}