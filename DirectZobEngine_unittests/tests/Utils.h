#pragma once
#ifdef WINDOWS
#include <Windows.h>
#endif

#include <string>

class MyUtils
{
public :
	static std::string GetResourcePath()
	{
#if defined(WINDOWS) && !defined(DIRECTZOB_CMAKE_TESTS)
		wchar_t wbuffer[MAX_PATH];
		char buffer[MAX_PATH];
		GetModuleFileName(NULL, wbuffer, MAX_PATH);
		sprintf(buffer, "%ls", wbuffer);
		std::string p = std::string(buffer);
		size_t i = p.find("DirectZobEngine_unittests");
		return p.substr(0, i) + "resources\\";
#else
		return "resources/";
#endif
	}
};