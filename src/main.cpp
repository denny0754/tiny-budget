#include "core/app/Application.hpp"

#ifdef NDEBUG
#if defined(_WIN64) or defined(_WIN32)
#include <windows.h>
int APIENTRY WinMain(HINSTANCE hInst, HINSTANCE hInstPrev, PSTR cmdline, int cmdshow)
{
	auto app = tb::core::Application();
	app.Run();
}
#endif
#else
int main()
{
	auto app = tb::core::Application();

	app.Run();
}
#endif
