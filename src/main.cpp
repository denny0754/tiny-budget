
#ifdef NDEBUG
#if defined(_WIN64) or defined(_WIN32)
#include <windows.h>
int APIENTRY WinMain(HINSTANCE hInst, HINSTANCE hInstPrev, PSTR cmdline, int cmdshow)
{

}
#endif
#else

int main()
{

}

#endif
