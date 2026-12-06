/* SH3 Quest VR 0.1.18, the PC VR release (SH3QuestVR.exe on Windows, with an OpenXR runtime): finding the player's
 * Silent Hill 3 folder when none is given (rt_core.c main: an argument or SH3_DIR come first), and a message box.
 * Apart from host_win.c and rt_core.c: windows.h and shlobj.h here clash with the runtime's own WINAPI macro (rt.h). */
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <string.h>

/* The game's folder holds its "data" folder and its sh3.exe (the port reads the game's own exe: rt_core.c load_exe). */
static int pc_has_data(const char *dir) {
    char p[600];
    snprintf(p, sizeof p, "%s\\data", dir);
    const DWORD a = GetFileAttributesA(p);
    snprintf(p, sizeof p, "%s\\sh3.exe", dir);
    const DWORD e = GetFileAttributesA(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && e != INVALID_FILE_ATTRIBUTES &&
           !(e & FILE_ATTRIBUTE_DIRECTORY);
}

void host_pc_tell(const char *text) { MessageBoxA(NULL, text, "Silent Hill 3 Quest VR", MB_OK | MB_ICONINFORMATION); }

/* The exe's own folder when it holds the game's data folder (the zip unpacked into the game's folder), else the folder
 * picked before (sh3vr_game_folder.txt beside the exe), else one picked now (saved there for next time); NULL when
 * the player picks none. */
const char *host_pc_game_folder(void) {
    static char dir[512];
    char exe_dir[512], saved[600];
    const DWORD n = GetModuleFileNameA(NULL, exe_dir, sizeof exe_dir);
    if (n == 0 || n >= sizeof exe_dir) return NULL;
    char *slash = strrchr(exe_dir, '\\');
    if (slash) *slash = 0;
    if (pc_has_data(exe_dir)) {
        snprintf(dir, sizeof dir, "%s", exe_dir);
        return dir;
    }
    snprintf(saved, sizeof saved, "%s\\sh3vr_game_folder.txt", exe_dir);
    FILE *f = fopen(saved, "r");
    if (f) {
        dir[0] = 0;
        if (fgets(dir, sizeof dir, f)) {
            size_t len = strlen(dir);
            while (len && (dir[len - 1] == '\n' || dir[len - 1] == '\r' || dir[len - 1] == ' ')) dir[--len] = 0;
        }
        fclose(f);
        if (dir[0] && pc_has_data(dir)) return dir;
    }
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    for (;;) {
        BROWSEINFOW bi;
        memset(&bi, 0, sizeof bi);
        bi.lpszTitle = L"Silent Hill 3 Quest VR: pick your Silent Hill 3 PC folder (the one with sh3.exe and the data "
                       L"folder). It is remembered for next time.";
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        PIDLIST_ABSOLUTE id = SHBrowseForFolderW(&bi);
        if (!id) return NULL;
        wchar_t w[MAX_PATH];
        const BOOL ok = SHGetPathFromIDListW(id, w);
        CoTaskMemFree((void *)id);
        if (ok && WideCharToMultiByte(CP_ACP, 0, w, -1, dir, sizeof dir, NULL, NULL) > 0 && pc_has_data(dir)) {
            f = fopen(saved, "w");
            if (f) {
                fprintf(f, "%s\n", dir);
                fclose(f);
            }
            return dir;
        }
        MessageBoxW(NULL, L"That folder has no sh3.exe and \"data\" folder. Pick the folder Silent Hill 3 (PC) is installed in: the "
                          L"one with sh3.exe and the data folder.",
                    L"Silent Hill 3 Quest VR", MB_OK | MB_ICONWARNING);
    }
}
#endif
