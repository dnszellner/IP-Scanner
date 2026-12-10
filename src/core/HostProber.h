// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "HostInfo.h"
#include "ScanOptions.h"

#include <atomic>
#include <functional>

class HostProber
{
public:
    /// Probe a single host IP according to scan options
    static HostInfo probe(quint32 ip,
                          const ScanOptions &options,
                          const std::atomic_bool *cancelFlag = nullptr,
                          const std::function<void()> &pauseHook = {});

    /// Reverse DNS lookup for an IPv4 address with timeout and cancellation support
    static QString reverseDns(quint32 ip, int timeoutMs = 1500, const std::atomic_bool *cancelFlag = nullptr);
};
