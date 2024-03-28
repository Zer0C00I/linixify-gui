#include <Windows.h>
#include <iostream>
#include <intrin.h>
#include <ShlObj.h>
#include <locale>
#include <codecvt>
#include <algorithm>
#include <archive_entry.h>
#include <archive.h>
#include <tinyxml2.h>
#include <regex>
#include <comutil.h>
#include <WbemCli.h>
#include <WinInet.h>
#include <iomanip>
#pragma comment(lib, "wbemuuid.lib")
#pragma comment(lib,"Wininet.lib")

void logMessage(const std::string& message) {
	std::ofstream logfile("logfile.txt", std::ios::app);
	if (logfile.is_open()) {
		std::time_t now = std::time(nullptr);
		struct tm timeinfo;
		localtime_s(&timeinfo, &now);
		char timestamp[20];
		std::strftime(timestamp, sizeof(timestamp), "[%Y-%m-%d %H:%M:%S] ", &timeinfo);
		logfile << std::put_time(&timeinfo, "[%Y-%m-%d %H:%M:%S] ") << message << std::endl;
		logfile.close();
	}
	else {
		std::cerr << "Error: Failed to open log file for writing." << std::endl;
	}
}


void GetSystemType() {
	HMODULE kernel32 = LoadLibraryW(L"kernel32.dll");
	if (kernel32 != NULL) {
		// Define the function pointer type using decltype
		using GetSystemFirmwareTableFunc = DWORD(WINAPI*)(DWORD, DWORD, PVOID, DWORD);

		// Retrieve the address of GetSystemFirmwareTable using GetProcAddress
		GetSystemFirmwareTableFunc pGetSystemFirmwareTable = reinterpret_cast<GetSystemFirmwareTableFunc>(
			GetProcAddress(kernel32, "GetSystemFirmwareTable"));

		if (pGetSystemFirmwareTable != NULL) {
			DWORD bufferSize = pGetSystemFirmwareTable('RSMB', 0, NULL, 0);

			if (bufferSize > 0) {
				std::cout << "UEFI firmware detected." << std::endl;
			}
			else {
				std::cout << "BIOS firmware detected." << std::endl;
			}
		}
		else {
			std::cout << "GetSystemFirmwareTable function not found." << std::endl;
		}

		FreeLibrary(kernel32);
	}
	else {
		std::cout << "Failed to load kernel32.dll." << std::endl;
	}
}

char getDiskNumberForDriveLetter(wchar_t driveLetter) {
	wchar_t volumePath[MAX_PATH];
	swprintf_s(volumePath, L"\\\\.\\%c:", driveLetter);

	HANDLE hVolume = CreateFileW(
		volumePath,
		GENERIC_READ,
		FILE_SHARE_READ | FILE_SHARE_WRITE,
		NULL,
		OPEN_EXISTING,
		0,
		NULL
	);

	if (hVolume == INVALID_HANDLE_VALUE) {
		throw std::runtime_error("Error opening volume.");
	}

	VOLUME_DISK_EXTENTS diskExtents;
	DWORD bytesReturned;

	if (!DeviceIoControl(
		hVolume,
		IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS,
		NULL,
		0,
		&diskExtents,
		sizeof(diskExtents),
		&bytesReturned,
		NULL
	)) {
		CloseHandle(hVolume);
		throw std::runtime_error("Error getting disk extents.");
	}
	CloseHandle(hVolume);
	return 'a' + static_cast<char>(diskExtents.Extents[0].DiskNumber);
}

int GetTypePhysicalDiskid() {
	HANDLE hVolume = CreateFileW(
		L"\\\\.\\C:",
		GENERIC_READ,
		FILE_SHARE_READ | FILE_SHARE_WRITE,
		NULL,
		OPEN_EXISTING,
		0,
		NULL
	);

	if (hVolume == INVALID_HANDLE_VALUE) {
		std::cerr << "Error opening volume. Error code: " << GetLastError() << std::endl;
		return -1;
	}

	VOLUME_DISK_EXTENTS diskExtents;
	DWORD bytesReturned;

	if (DeviceIoControl(
		hVolume,
		IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS,
		NULL,
		0,
		&diskExtents,
		sizeof(diskExtents),
		&bytesReturned,
		NULL
	)) {
		// Assuming there's at least one extent
		int diskNumber = diskExtents.Extents[0].DiskNumber;

		CloseHandle(hVolume);

		return diskNumber;
	}
	else {
		std::cerr << "Error getting disk extents. Error code: " << GetLastError() << std::endl;
		CloseHandle(hVolume);
		return -1;
	}
}

std::string GetTypeDiskDevice() {
	HANDLE hVolume = CreateFileW(
		L"\\\\.\\C:",
		GENERIC_READ,
		FILE_SHARE_READ | FILE_SHARE_WRITE,
		NULL,
		OPEN_EXISTING,
		0,
		NULL
	);

	if (hVolume == INVALID_HANDLE_VALUE) {
		std::cerr << "Error opening volume. Error code: " << GetLastError() << std::endl;
		exit(-1);
	}

	VOLUME_DISK_EXTENTS diskExtents;
	DWORD bytesReturned;

	if (DeviceIoControl(
		hVolume,
		IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS,
		NULL,
		0,
		&diskExtents,
		sizeof(diskExtents),
		&bytesReturned,
		NULL
	)) {
		//std::wcout << L"Disk #" << diskExtents.Extents[0].DiskNumber << std::endl;

		wchar_t deviceID[MAX_PATH];
		swprintf_s(deviceID, L"\\\\.\\PHYSICALDRIVE%d", diskExtents.Extents[0].DiskNumber);

		CoInitializeEx(0, COINIT_MULTITHREADED);
		CoInitializeSecurity(
			NULL,
			-1,
			NULL,
			NULL,
			RPC_C_AUTHN_LEVEL_DEFAULT,
			RPC_C_IMP_LEVEL_IMPERSONATE,
			NULL,
			EOAC_NONE,
			NULL
		);

		IWbemLocator* pLoc = NULL;
		IWbemServices* pSvc = NULL;

		CoCreateInstance(
			CLSID_WbemLocator,
			0,
			CLSCTX_INPROC_SERVER,
			IID_IWbemLocator,
			(LPVOID*)&pLoc
		);

		pLoc->ConnectServer(
			_bstr_t(L"ROOT\\CIMV2"),
			NULL,
			NULL,
			0,
			NULL,
			0,
			0,
			&pSvc
		);

		BSTR query = SysAllocString(L"SELECT * FROM Win32_DiskDrive");
		IEnumWbemClassObject* pEnumerator = NULL;
		pSvc->ExecQuery(
			BSTR(L"WQL"),
			query,
			WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
			NULL,
			&pEnumerator
		);

		IWbemClassObject* pclsObj = NULL;
		ULONG uReturn = 0;

		while (pEnumerator) {
			pEnumerator->Next(WBEM_INFINITE, 1, &pclsObj, &uReturn);

			if (uReturn == 0)
				break;

			VARIANT vtDeviceID;
			pclsObj->Get(L"DeviceID", 0, &vtDeviceID, 0, 0);

			VARIANT vtPNPDeviceID;
			pclsObj->Get(L"PNPDeviceID", 0, &vtPNPDeviceID, 0, 0);

			if (wcscmp(deviceID, vtDeviceID.bstrVal) == 0) {
				std::wstring pnpDeviceID = vtPNPDeviceID.bstrVal;
				char driveLetter = getDiskNumberForDriveLetter('C');
				//std::cout << "DiskLetter: " << driveLetter << std::endl;

				if (pnpDeviceID.find(L"NVME") != std::wstring::npos) {
					//std::wcout << L"/dev/nvme0n1" << std::endl;
					return "/dev/nvme0n1";
				}
				else if (pnpDeviceID.find(L"SCSI") != std::wstring::npos || pnpDeviceID.find(L"IDE") != std::wstring::npos) {
					//std::wcout << L"/dev/sdX" << std::endl;
					return std::string("/dev/sd") + driveLetter;
				}

				break;
			}

			VariantClear(&vtDeviceID);
			VariantClear(&vtPNPDeviceID);
			pclsObj->Release();
		}

		pLoc->Release();
		pSvc->Release();
		pEnumerator->Release();
		CoUninitialize();
	}
	else {
		std::cerr << "Error getting disk extents. Error code: " << GetLastError() << std::endl;
	}

	CloseHandle(hVolume);
	return 0;
}

std::string ExecuteCommand(const wchar_t* command) {
	std::string output;

	SECURITY_ATTRIBUTES saAttr;
	saAttr.nLength = sizeof(SECURITY_ATTRIBUTES);
	saAttr.bInheritHandle = TRUE;
	saAttr.lpSecurityDescriptor = nullptr;

	HANDLE g_hChildStd_OUT_Rd = nullptr;
	HANDLE g_hChildStd_OUT_Wr = nullptr;

	if (!CreatePipe(&g_hChildStd_OUT_Rd, &g_hChildStd_OUT_Wr, &saAttr, 0)) {
		return "Error creating pipe.";
	}

	STARTUPINFOW siStartInfo;
	PROCESS_INFORMATION piProcInfo;

	ZeroMemory(&piProcInfo, sizeof(PROCESS_INFORMATION));
	ZeroMemory(&siStartInfo, sizeof(STARTUPINFOW));

	siStartInfo.cb = sizeof(STARTUPINFOW);
	siStartInfo.hStdError = g_hChildStd_OUT_Wr;
	siStartInfo.hStdOutput = g_hChildStd_OUT_Wr;
	siStartInfo.dwFlags |= STARTF_USESTDHANDLES;

	PVOID OldValue = nullptr;
	if (Wow64DisableWow64FsRedirection(&OldValue)) {
		if (!CreateProcessW(NULL, (LPWSTR)command, NULL, NULL, TRUE, 0, NULL, NULL, &siStartInfo, &piProcInfo)) {
			return "Error creating process.";
		}

		CloseHandle(g_hChildStd_OUT_Wr);

		char buf[1024];
		DWORD bytesRead;

		while (ReadFile(g_hChildStd_OUT_Rd, buf, sizeof(buf), &bytesRead, nullptr) && bytesRead != 0) {
			output.append(buf, bytesRead);
		}

		CloseHandle(g_hChildStd_OUT_Rd);

		WaitForSingleObject(piProcInfo.hProcess, INFINITE);
		CloseHandle(piProcInfo.hProcess);
		CloseHandle(piProcInfo.hThread);

		PVOID RestoreValue = nullptr;
		Wow64RevertWow64FsRedirection(OldValue);
	}
	else {
		if (!CreateProcessW(NULL, (LPWSTR)command, NULL, NULL, TRUE, 0, NULL, NULL, &siStartInfo, &piProcInfo)) {
			return "Error creating process.";
		}
		CloseHandle(g_hChildStd_OUT_Wr);

		char buf[1024];
		DWORD bytesRead;

		while (ReadFile(g_hChildStd_OUT_Rd, buf, sizeof(buf), &bytesRead, nullptr) && bytesRead != 0) {
			output.append(buf, bytesRead);
		}

		CloseHandle(g_hChildStd_OUT_Rd);

		WaitForSingleObject(piProcInfo.hProcess, INFINITE);
		CloseHandle(piProcInfo.hProcess);
		CloseHandle(piProcInfo.hThread);
	}

	return output;
}

bool CheckRegistryKeyExists(HKEY hKey, LPCWSTR subkey) {
	HKEY testKey;
	LONG result = RegOpenKeyExW(hKey, subkey, 0, KEY_READ, &testKey);
	if (result == ERROR_SUCCESS) {
		RegCloseKey(testKey);
		return true;
	}
	return false;
}

bool copyFile(const std::string& sourceFile, const std::string& destinationFile) {
	std::ifstream source(sourceFile, std::ios::binary);
	if (!source) {
		std::cerr << "Failed to open source file: " << sourceFile << std::endl;
		return false;
	}

	std::ofstream dest(destinationFile, std::ios::binary);
	if (!dest) {
		std::cerr << "Failed to open destination file: " << destinationFile << std::endl;
		return false;
	}

	dest << source.rdbuf();

	if (!dest.good()) {
		std::cerr << "Error occurred during file copying." << std::endl;
		return false;
	}

	return true;
}

bool moveFile(const std::string& source, const std::string& destination) {
	std::ifstream srcFile(source, std::ios::binary);
	std::ofstream destFile(destination, std::ios::binary);

	if (!srcFile.is_open() || !destFile.is_open()) {
		std::cerr << "Failed to open files for moving: " << source << " -> " << destination << std::endl;
		return false;
	}

	destFile << srcFile.rdbuf();

	srcFile.close();
	destFile.close();

	if (std::remove(source.c_str()) != 0) {
		std::cerr << "Failed to delete source file: " << source << std::endl;
		return false;
	}

	return true;
}

int progress_callback(void* clientp, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow) {
	HWND hProgressBar = static_cast<HWND>(clientp);

	double progress = (dlnow > 0) ? (double)dlnow / (double)dltotal * 100.0 : 0.0;
	SendMessage(hProgressBar, PBM_SETPOS, (WPARAM)progress, 0);

	return 0;
}

void DownloadDirectoryCheck(const std::wstring& directory) {
	struct _stat info;
	if (_wstat(directory.c_str(), &info) != 0) {
		// Directory does not exist, create it
		if (_wmkdir(directory.c_str()) != 0) {
			throw std::runtime_error("Failed to create directory.");
		}
		logMessage("Directory created: " + std::string(directory.begin(), directory.end()));
	}
	else if (!(info.st_mode & S_IFDIR)) {
		// Path exists but is not a directory
		throw std::runtime_error("A file with the same name as the desired directory already exists.");
	}
}

void download(const std::string& url, const std::string& name, std::wstring filePath, std::wstring extension, std::string verbose = "", HWND hProgressBar = nullptr) {
	try {
		CURL* curl;
		FILE* fp;
		CURLcode res;

		std::wstring curlfilePath = filePath + L"\\" + std::wstring(name.begin(), name.end()) + extension;

		logMessage("Starting download from URL: " + url);

		curl = curl_easy_init();
		if (!curl) {
			throw std::runtime_error("Failed to initialize CURL.");
		}

		DownloadDirectoryCheck(filePath.c_str());

		fp = _wfopen(curlfilePath.c_str(), L"wb");
		if (!fp) {
			throw std::runtime_error("Failed to open file for writing.");
		}

		curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
		curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, NULL);
		curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
		curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
		curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
		curl_easy_setopt(curl, CURLOPT_NOPROGRESS, TRUE);

		if (verbose == "verbose") {
			curl_easy_setopt(curl, CURLOPT_NOPROGRESS, FALSE);
			curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, progress_callback);
			curl_easy_setopt(curl, CURLOPT_XFERINFODATA, hProgressBar);
			logMessage("Verbose mode enabled for download.");
		}

		curl_easy_setopt(curl, CURLOPT_WRITEDATA, fp);
		res = curl_easy_perform(curl);

		if (res != CURLE_OK) {
			throw std::runtime_error("Error during download: " + std::string(curl_easy_strerror(res)));
		}

		logMessage("Download completed successfully.");

		fclose(fp);
		curl_easy_cleanup(curl);
	}
	catch (const std::exception& e) {
		logMessage("Error during download: " + std::string(e.what()));
		MessageBox(NULL, e.what(), "Error", MB_OK | MB_ICONERROR);
	}
	catch (...) {
		logMessage("Unknown error occurred during download.");
		MessageBox(NULL, "An unknown error occurred during download", "Error", MB_OK | MB_ICONERROR);
	}
}

std::wstring GetProgramDataPath() {
	PWSTR programDataPath = nullptr;

	HRESULT result = SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &programDataPath);

	if (SUCCEEDED(result)) {
		std::wstring programDataLocation(programDataPath);

		CoTaskMemFree(programDataPath);

		return programDataLocation;
	}
	else {
		std::cerr << "Failed to retrieve ProgramData location" << std::endl;
		return L"";
	}
}

//std::wstring GetDownloadsFolderPath() {
//	PWSTR path = nullptr;
//	std::wstring downloadsPath;
//
//	// Use SHGetKnownFolderPath for Vista and newer OS
//	HRESULT hr = SHGetKnownFolderPath(FOLDERID_Downloads, 0, NULL, &path);
//	if (SUCCEEDED(hr)) {
//		downloadsPath = path;
//		CoTaskMemFree(path);
//	}
//	else {
//		// Fallback to SHGetFolderPathW for older OS like XP
//		WCHAR szPath[MAX_PATH];
//		if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, 0, szPath))) {
//			downloadsPath = szPath;
//			downloadsPath += L"\\Downloads";
//		}
//	}
//
//	return downloadsPath;
//}

bool isValidHostname(const std::string& hostname) {
	std::regex pattern("^[a-z0-9]+(([a-z0-9-])*[a-z0-9]+)*$");

	return std::regex_match(hostname, pattern);
}

bool isValidUsername(const std::string& username) {
	std::regex pattern("^[a-z][-a-z0-9]*$");

	return std::regex_match(username, pattern);
}

bool isCpuX64Supported() {
	int cpuid[4] = { 0 };

	__cpuid(cpuid, 0x80000000);
	if (cpuid[0] < 0x80000001) {
		// Extended information is not supported, assume long mode is not supported
		return false;
	}

	// Check bit 29 of the last returned integer (ECX register) for long mode support
	__cpuid(cpuid, 0x80000001);
	return (cpuid[3] & (1 << 29)) != 0;
}

bool isCharging() {
	SYSTEM_POWER_STATUS powerStatus;

	if (GetSystemPowerStatus(&powerStatus)) {
		return powerStatus.ACLineStatus == AC_LINE_ONLINE;
	}
	else {
		std::cerr << "Error in retrieving power status." << std::endl;
		return false;
	}
}

bool hasInternetAccess() {
	DWORD flags = 0;
	bool connected = InternetGetConnectedState(&flags, 0);

	return connected && !(flags & INTERNET_CONNECTION_OFFLINE);
}

bool isSecureBoot() {
	HKEY hKey;
	DWORD uefiSecureBootEnabled;
	DWORD dataSize = sizeof(DWORD);
	LPCWSTR registryPath = L"SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State";

	if (CheckRegistryKeyExists(HKEY_LOCAL_MACHINE, registryPath)) {
		if (ERROR_SUCCESS == RegOpenKeyExW(HKEY_LOCAL_MACHINE, registryPath, 0, KEY_QUERY_VALUE, &hKey)) {
			if (RegQueryValueExW(hKey, L"UEFISecureBootEnabled", nullptr, nullptr, reinterpret_cast<LPBYTE>(&uefiSecureBootEnabled), &dataSize) == ERROR_SUCCESS) {
				std::cout << "UEFISecureBootEnabled value read from registry: " << uefiSecureBootEnabled << std::endl;
				RegCloseKey(hKey);
				return (uefiSecureBootEnabled != 0);
			}
			else {
				std::cerr << "Error reading registry value." << std::endl;
				RegCloseKey(hKey);
				return false;
			}
		}
		else {
			std::cerr << "Error opening registry key." << std::endl;
			return false;
		}
	}
	else {
		std::cerr << "Registry key does not exist." << std::endl;
		return false;
	}
}

bool isWindowsUpdateRebootPending() {
	const wchar_t* regKeyPath = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WindowsUpdate\\Auto Update\\RebootRequired";

	HKEY hKey;
	LONG result = RegOpenKeyExW(HKEY_LOCAL_MACHINE, regKeyPath, 0, KEY_READ, &hKey);

	if (result == ERROR_SUCCESS) {
		RegCloseKey(hKey);
		return true;
	}
	else if (result == ERROR_FILE_NOT_FOUND) {
		return false;
	}
	else {
		return false;
	}
}

std::string formatWindowsCode(const std::string& format) {
	int bufferSize = GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_SISO639LANGNAME, NULL, 0);
	wchar_t* langBuffer = new wchar_t[bufferSize];
	GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_SISO639LANGNAME, langBuffer, bufferSize);
	std::wstring languageCode(langBuffer);
	delete[] langBuffer;

	bufferSize = GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_SISO3166CTRYNAME, NULL, 0);
	wchar_t* countryBuffer = new wchar_t[bufferSize];
	GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_SISO3166CTRYNAME, countryBuffer, bufferSize);
	std::wstring countryCode(countryBuffer);
	delete[] countryBuffer;

	for (size_t i = 0; i < countryCode.length(); ++i) {
		if (countryCode[i] == L'-') {
			countryCode[i] = L'_';
		}
	}

	std::wstring formattedCode;

	if (format == "locale") {
		formattedCode = languageCode + L"_" + countryCode + L".UTF-8";
	}
	else if (format == "lang") {
		formattedCode = languageCode;
	}
	else if (format == "country") {
		std::transform(countryCode.begin(), countryCode.end(), countryCode.begin(), ::towlower);
		formattedCode = countryCode;
	}

	std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
	return converter.to_bytes(formattedCode);
}

void replacePlaceholder(std::string& content, const std::string& placeholder, const std::string& value) {
	size_t pos = content.find(placeholder);
	while (pos != std::string::npos) {
		content.replace(pos, placeholder.length(), value);
		pos = content.find(placeholder);
	}
}

//archive handling
static int copy_data(struct archive* ar, struct archive* aw) {
	int r;
	const void* buff;
	size_t size;
	la_int64_t offset;

	for (;;) {
		r = archive_read_data_block(ar, &buff, &size, &offset);
		if (r == ARCHIVE_EOF)
			return (ARCHIVE_OK);
		if (r < ARCHIVE_OK)
			return (r);
		r = archive_write_data_block(aw, buff, size, offset);
		if (r < ARCHIVE_OK) {
			fprintf(stderr, "%s\n", archive_error_string(aw));
			return (r);
		}
	}
}

bool extract(const char* zip_filename, const char* extract_dir) {
	struct archive* a;
	struct archive* ext;
	struct archive_entry* entry;
	int flags;
	int r;

	flags = ARCHIVE_EXTRACT_TIME | ARCHIVE_EXTRACT_PERM | ARCHIVE_EXTRACT_ACL | ARCHIVE_EXTRACT_FFLAGS;

	a = archive_read_new();
	archive_read_support_format_all(a);
	archive_read_support_filter_all(a);
	ext = archive_write_disk_new();
	archive_write_disk_set_options(ext, flags);
	archive_write_disk_set_standard_lookup(ext);
	if ((r = archive_read_open_filename(a, zip_filename, 10240))) {
		fprintf(stderr, "Error opening archive: %s\n", archive_error_string(a));
		return false;
	}
	while (archive_read_next_header(a, &entry) == ARCHIVE_OK) {
		const char* entry_path = archive_entry_pathname(entry);
		char extract_path[FILENAME_MAX];
		snprintf(extract_path, sizeof(extract_path), "%s/%s", extract_dir, entry_path);

		archive_entry_set_pathname(entry, extract_path);
		r = archive_write_header(ext, entry);
		if (r < ARCHIVE_OK) {
			fprintf(stderr, "%s\n", archive_error_string(ext));
			return false;
		}
		else if (archive_entry_size(entry) > 0) {
			r = copy_data(a, ext);
			if (r < ARCHIVE_OK) {
				fprintf(stderr, "%s\n", archive_error_string(ext));
				return false;
			}
		}
		r = archive_write_finish_entry(ext);
		if (r < ARCHIVE_OK) {
			fprintf(stderr, "%s\n", archive_error_string(ext));
			return false;
		}
	}
	archive_read_close(a);
	archive_read_free(a);
	archive_write_close(ext);
	archive_write_free(ext);
	return true;
}

std::wstring getWindowsTimeZoneID() {
	DYNAMIC_TIME_ZONE_INFORMATION timeZoneInfo;
	DWORD result = GetDynamicTimeZoneInformation(&timeZoneInfo);

	if (result == TIME_ZONE_ID_INVALID) {
		std::cerr << "Failed to retrieve dynamic time zone information. Error code: " << GetLastError() << std::endl;
		return L"";
	}

	std::wstring timeZoneID(timeZoneInfo.TimeZoneKeyName);
	return timeZoneID;
}

std::wstring getWindowsCountryCode() {
	int bufferSize = GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_SISO3166CTRYNAME, NULL, 0);
	wchar_t* countryBuffer = new wchar_t[bufferSize];
	GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_SISO3166CTRYNAME, countryBuffer, bufferSize);
	std::wstring countryCode(countryBuffer);
	delete[] countryBuffer;
	return countryCode;
}

std::wstring getLinuxTimeZone() {
	if (!hasInternetAccess()) {
		MessageBox(NULL, "No internet access.", "Error", MB_OK | MB_ICONERROR);
		exit(-1);
	}
	std::string url = "https://raw.githubusercontent.com/unicode-org/cldr/master/common/supplemental/windowsZones.xml";
	std::string TempPath = (std::getenv("TEMP"));
	std::wstring path(TempPath.begin(), TempPath.end());
	download(url, "windowsZones", path, L".xml");

	tinyxml2::XMLDocument doc;
	std::string pathStr(path.begin(), path.end());
	doc.LoadFile((pathStr + "\\windowsZones.xml").c_str());

	if (doc.Error() != tinyxml2::XML_SUCCESS) {
		std::cerr << "Failed to load XML document. Error code: " << doc.ErrorID() << std::endl;
		return L"";
	}

	std::wstring windowsTimeZone = getWindowsTimeZoneID();
	std::wstring territory = getWindowsCountryCode();

	tinyxml2::XMLElement* mapTimezonesElement = doc.FirstChildElement("supplementalData")->FirstChildElement("windowsZones")->FirstChildElement("mapTimezones");

	if (!mapTimezonesElement) {
		std::cerr << "Invalid XML structure. 'mapTimezones' element not found." << std::endl;
		return L"";
	}

	// Iterate over child nodes of 'mapTimezones' element
	for (tinyxml2::XMLElement* node = mapTimezonesElement->FirstChildElement(); node; node = node->NextSiblingElement()) {
		const char* otherAttribute = node->Attribute("other");
		const char* territoryAttribute = node->Attribute("territory");
		const char* typeAttribute = node->Attribute("type");

		if (otherAttribute && territoryAttribute && typeAttribute) {
			std::wstring other(otherAttribute, otherAttribute + strlen(otherAttribute));
			std::wstring territoryStr(territoryAttribute, territoryAttribute + strlen(territoryAttribute));

			if (other == windowsTimeZone && territoryStr == territory) {
				std::wstring fullTimeZone(typeAttribute, typeAttribute + strlen(typeAttribute));

				size_t spacePos = fullTimeZone.find(L' ');
				if (spacePos != std::wstring::npos) {
					return fullTimeZone.substr(0, spacePos);
				}
				else {
					return fullTimeZone;
				}
			}
		}
	}

	// If exact match not found, generic territory '001'
	for (tinyxml2::XMLElement* node = mapTimezonesElement->FirstChildElement(); node; node = node->NextSiblingElement()) {
		const char* otherAttribute = node->Attribute("other");
		const char* territoryAttribute = node->Attribute("territory");
		const char* typeAttribute = node->Attribute("type");

		if (otherAttribute && territoryAttribute && typeAttribute) {
			std::wstring other(otherAttribute, otherAttribute + strlen(otherAttribute));

			if (other == windowsTimeZone && std::string(territoryAttribute) == "001") {
				std::wstring fullTimeZone(typeAttribute, typeAttribute + strlen(typeAttribute));
				size_t spacePos = fullTimeZone.find(L' ');
				if (spacePos != std::wstring::npos) {
					return fullTimeZone.substr(0, spacePos);
				}
				else {
					return fullTimeZone;
				}
			}
		}
	}
	return L"";
}

void turnOffHibernationAndFastStart() {
	// Turn off hibernation
	system("powercfg.exe /h off");

	// Disable Hiberboot
	system("REG ADD \"HKLM\\SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Power\" /V HiberbootEnabled /T REG_DWORD /D 0 /F");
}

void RebootComputer() {
	HANDLE hToken;
	TOKEN_PRIVILEGES tkp;

	if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
	}

	if (!LookupPrivilegeValue(NULL, SE_SHUTDOWN_NAME, &tkp.Privileges[0].Luid)) {
	}

	tkp.PrivilegeCount = 1;
	tkp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

	if (!AdjustTokenPrivileges(hToken, FALSE, &tkp, 0, NULL, NULL)) {
		CloseHandle(hToken);
	}

	CloseHandle(hToken);

	if (!ExitWindowsEx(EWX_REBOOT, SHTDN_REASON_MAJOR_OPERATINGSYSTEM | SHTDN_REASON_MINOR_RECONFIG)) {
		DWORD dwError = GetLastError();
		std::cerr << "Failed to reboot the computer. Error code: " << dwError << std::endl;
	}
	else {
		std::cout << "Computer is rebooting..." << std::endl;
	}
}