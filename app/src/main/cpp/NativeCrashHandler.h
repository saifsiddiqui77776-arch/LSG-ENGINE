#pragma once

/** Installs signal handlers that write a bounded crash report below FilesDir/crash.
 * Call once from the game thread before the render loop starts. */
void InstallNativeCrashHandler(const char* FilesDir);

/** Logs a report left by the previous process and renames it to *-reported.txt. */
void ReportPreviousNativeCrash(const char* FilesDir);
