#pragma once

#include "Containers/Ticker.h"
#include "TNWKFramePacingPolicy.h"
#include "UObject/WeakObjectPtrTemplates.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsApplication.h"
#endif

class UGameInstance;
class UGameUserSettings;

class FTNWKFramePacer final
#if PLATFORM_WINDOWS
    : private IWindowsMessageHandler
#endif
{
public:
    FTNWKFramePacer(UGameInstance* InGame, UGameUserSettings* InSettings);
    ~FTNWKFramePacer();

    bool Apply(int32 InTargetFramesPerSecond, bool bInBenchmark);
    void RestorePlayPacing();

private:
    void QueueRefresh();
    bool Refresh();

#if PLATFORM_WINDOWS
    virtual bool ProcessMessage(HWND Window, uint32 Message, WPARAM WParam, LPARAM LParam, int32& OutResult) override;
    HWND GetViewportWindow() const;
    HMONITOR Display = nullptr;
    TWeakPtr<FWindowsApplication> WindowsApplication;
#endif

    TWeakObjectPtr<UGameInstance> Game;
    TWeakObjectPtr<UGameUserSettings> Settings;
    FTNWKDisplayRefreshRate RefreshRate;
    FDelegateHandle ViewportSubscription;
    FDelegateHandle ReactivationSubscription;
    FTSTicker::FDelegateHandle RefreshTicker;
    int32 TargetFramesPerSecond = 0;
    bool bBenchmark = false;
    bool bApplied = false;
};
