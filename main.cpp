#include "resource.h"
#include <iostream>
#include <Windows.h>
#include <tinyxml2.h>
#include <vector>
#include <string>

#include <curl/curl.h>
// Dialog procedure

struct Download {
	std::string name;
	std::string url;
};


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
			std::cout << "Error: Root element not found." << std::endl;
			return false;
		}
	}
	else {
		std::cout << "Error: Failed to load XML file." << std::endl;
		return false;
	}
}



INT_PTR CALLBACK DialogProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
        // Initialization code here
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDQUIT:
            EndDialog(hwndDlg, LOWORD(wParam));
            return TRUE;
        case IDCANCEL:
            EndDialog(hwndDlg, LOWORD(wParam));
            return TRUE;
        }
        break;
    }
   return FALSE;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    DialogBox(hInstance, MAKEINTRESOURCE(IDD_DIALOG1), NULL, DialogProc);

    return 0;
}
