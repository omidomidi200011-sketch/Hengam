#pragma once
#include <windows.h>
namespace hengam {
constexpr UINT kTrayCallbackMessage = WM_APP + 1;
constexpr UINT_PTR kPollTimerId = 1;
constexpr UINT kPollIntervalMs = 50;
constexpr ULONGLONG kTrayRetryIntervalMs = 5000;
constexpr ULONGLONG kPopoverDataWaitMs = 1200;
constexpr ULONGLONG kPopoverHoverDelayMs = 500;
constexpr ULONGLONG kTopMostReassertIntervalMs = 500;
constexpr UINT kTrayStartupCommand = 40002;
constexpr UINT kTrayExitCommand = 40003;
constexpr UINT kTrayAboutCommand = 40004;
constexpr wchar_t kInstanceMutexName[] = L"Local\\Hengam.Instance";
}  // namespace hengam
