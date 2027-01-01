#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <powrprof.h>
#include <evntrace.h>
#include <evntcons.h>
#include <tdh.h>
#include <pdh.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <wchar.h>
#include <limits.h>
typedef unsigned long long U64;
#include "options.h"
static unsigned activeAlertBits(void);
static BOOL stripNeeded(const Config *c);
static void clearFrameLimit(void);
static BOOL iconPickerVisible(void);
#include "pawnio.h"
#include "ryzen.h"
static BOOL fanPageVisible(void);
static unsigned fanRunning,fanSensorInputs;
#include "fan-board.h"
#include "fan-gpu.h"
#include "telemetry.h"
#include "present.h"
#include "trace.h"
#include "render.h"
