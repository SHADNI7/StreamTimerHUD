# StreamTimer HUD installer source v1.2.10
This release installs the native plugin 1.2.9. Windows x64 launcher built with MSVC, not GCC.
Use VS 2022 x64 Native Tools in Installer_Source:
    rc.exe /fo installer.res installer.rc
    cl.exe /O2 /MT /utf-8 /W4 /WX /D_CRT_SECURE_NO_WARNINGS /Tc launcher.c installer.res /link /SUBSYSTEM:WINDOWS /MACHINE:X64 /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA /MANIFEST:NO /OUT:StreamTimerHUD_Setup_v1.2.10_x64.exe user32.lib
The bundled payload.dat contains the verified script and plugin package. The launcher extracts an installer-owned temporary file, verifies byte identity, holds a read-sharing lock, runs system Windows PowerShell, waits, and removes only its own temporary file. The script verifies SHA256, exact owned files, OBS closed, and uses confirmed removal with backups and rollback.
Plugin ZIP SHA256: 82B67CDD8F678A078B2F44044D35AB113859B78CE6E38123EEA57A8664B73F8C
Plugin DLL SHA256: 8014D46CAB57215D79232B8E0E88E9FF646423DBED68EC408D54814673BA1BFA
Public build: see README and docs/build-public.md at repository root. This EXE contains the privacy-clean rebuilt plugin; original local 1.2.9 is recognized via the legacy hash.
