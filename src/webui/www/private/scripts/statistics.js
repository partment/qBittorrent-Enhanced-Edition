/*
 * MIT License
 * Copyright (C) 2025 Thomas Piccirello <thomas@piccirello.com>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

"use strict";

window.qBittorrent ??= {};
window.qBittorrent.Statistics ??= (() => {
    const exports = () => {
        return {
            save: save,
            render: render,
            hasDiskStats: () => statistics.hasDiskStats,
        };
    };

    const statistics = {
        hasDiskStats: false,
        alltimeDL: 0,
        alltimeUL: 0,
        totalWastedSession: 0,
        globalRatio: 0,
        totalPeerConnections: 0,
        readCacheHits: 0,
        totalBuffersSize: 0,
        writeCacheOverload: 0,
        readCacheOverload: 0,
        queuedIOJobs: 0,
        averageTimeInQueue: 0,
        totalQueuedSize: 0,
        requestLatency: 0,
        // Tracker statistics
        queuedTrackerAnnounces: 0
    };

    const save = (serverState) => {
        statistics.hasDiskStats = Boolean(serverState.has_disk_io_stats);
        statistics.alltimeDL = serverState.alltime_dl;
        statistics.alltimeUL = serverState.alltime_ul;
        statistics.totalWastedSession = serverState.total_wasted_session;
        statistics.globalRatio = serverState.global_ratio;
        statistics.totalPeerConnections = serverState.total_peer_connections;
        statistics.readCacheHits = serverState.read_cache_hits;
        statistics.totalBuffersSize = serverState.total_buffers_size;
        statistics.writeCacheOverload = serverState.write_cache_overload;
        statistics.readCacheOverload = serverState.read_cache_overload;
        statistics.queuedIOJobs = serverState.queued_io_jobs;
        statistics.averageTimeInQueue = serverState.average_time_queue;
        statistics.totalQueuedSize = serverState.total_queued_size;
        statistics.requestLatency = serverState.request_latency;
        // Tracker statistics
        statistics.queuedTrackerAnnounces = serverState.queued_tracker_announces;
    };

    const duration = (us) => {
        if (us < 0)
            return "—";
        if (us < 1000)
            return `${us} μs`;
        if (us < 1000000)
            return `${(us / 1000).toFixed(1)} ms`;
        return `${(us / 1000000).toFixed(1)} s`;
    };

    const jobCount = (counts) => counts.reads + counts.writes + counts.hashes + counts.other;

    const describeJobs = (counts) => {
        const jobs = [];
        if (counts.reads > 0)
            jobs.push("QBT_TR(Reads %1)QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", counts.reads));
        if (counts.writes > 0)
            jobs.push("QBT_TR(Writes %1)QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", counts.writes));
        if (counts.hashes > 0)
            jobs.push("QBT_TR(Hash checks %1)QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", counts.hashes));
        if (counts.other > 0)
            jobs.push("QBT_TR(Other %1)QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", counts.other));
        return jobs.join(", ") || "QBT_TR(None)QBT_TR[CONTEXT=DiskIOStatsWidget]";
    };

    const deviceName = (device) => {
        let name = (device.name === device.id) ? "" : device.name;
        if (device.id.startsWith("device:")) {
            const disk = "QBT_TR(Disk %1)QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", device.id.slice(7).split("/").at(-1));
            name = name ? `${name}  ${disk}` : disk;
        }
        name ||= device.id;
        if (["hdd", "ssd"].includes(device.type))
            return `${name} (${device.type.toUpperCase()})`;
        if (device.type === "remote")
            return "QBT_TR(%1 (remote))QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", () => name);
        return name;
    };

    const deviceState = (device) => {
        if (device.write_limited)
            return "QBT_TR(Write limit reached)QBT_TR[CONTEXT=DiskIOStatsWidget]";
        if (device.running.reads && device.running.writes)
            return "QBT_TR(Reading and writing)QBT_TR[CONTEXT=DiskIOStatsWidget]";
        if (device.running.writes)
            return "QBT_TR(Writing)QBT_TR[CONTEXT=DiskIOStatsWidget]";
        if (device.running.reads)
            return "QBT_TR(Reading)QBT_TR[CONTEXT=DiskIOStatsWidget]";
        if (device.running.hashes)
            return "QBT_TR(Hashing)QBT_TR[CONTEXT=DiskIOStatsWidget]";
        if (device.running.other)
            return "QBT_TR(Busy)QBT_TR[CONTEXT=DiskIOStatsWidget]";
        if (jobCount(device.queued))
            return "QBT_TR(Waiting)QBT_TR[CONTEXT=DiskIOStatsWidget]";
        if (device.pending_write_bytes > 0)
            return "QBT_TR(Pending writes)QBT_TR[CONTEXT=DiskIOStatsWidget]";
        return "QBT_TR(Idle)QBT_TR[CONTEXT=DiskIOStatsWidget]";
    };

    const renderDiskStats = (stats) => {
        const unit = window.qBittorrent.Misc.friendlyUnit;
        const rate = (bytes) => (bytes < 0) ? "—" : unit(bytes, true);
        const peers = (count) => `${count} / ${stats.peers} (${(stats.peers ? (100 * count / stats.peers) : 0).toFixed(1)}%)`;
        const set = (id, text) => {
            document.getElementById(id).textContent = text;
        };
        set("diskPool", "QBT_TR(Disk I/O · %1 · Devices: %2)QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", stats.backend).replace("%2", stats.devices.length));
        const configured = (stats.io_limit === stats.io_configured) ? "" : "QBT_TR( (configured %1))QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", stats.io_configured);
        set("diskThreads", `${stats.io_busy} / ${stats.io_limit}${configured}`);
        set("diskHashThreads", (stats.hash_limit > 0) ? `${stats.hash_busy} / ${stats.hash_limit}` : "QBT_TR(Shared)QBT_TR[CONTEXT=DiskIOStatsWidget]");
        set("diskQueued", stats.queued_jobs);
        const pending = `${unit(stats.pending_write_bytes, false)} / ${unit(stats.write_limit_bytes, false)}`;
        set("diskPending", stats.write_limited ? "QBT_TR(%1 (global limit reached))QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", pending) : pending);
        set("diskWritePeers", peers(stats.peers_waiting_write));
        set("diskReadPeers", peers(stats.peers_waiting_read));
        set("diskWait", duration(stats.average_queue_time_us));
        set("diskLatency", duration(stats.request_latency_us));

        const body = document.querySelector("#diskTable tbody");
        const select = (device) => {
            body.dataset.selected = device?.id ?? "";
            for (const row of body.rows) {
                const selected = row.dataset.id === device?.id;
                row.classList.toggle("selected", selected);
                row.querySelector("button").setAttribute("aria-pressed", selected.toString());
            }
            if (!device) {
                set("diskDetailTitle", "QBT_TR(Job details)QBT_TR[CONTEXT=DiskIOStatsWidget]");
                set("diskDetails", "QBT_TR(No active disks)QBT_TR[CONTEXT=DiskIOStatsWidget]");
                return;
            }
            const kinds = {
                read: "QBT_TR(Read)QBT_TR[CONTEXT=DiskIOStatsWidget]",
                write: "QBT_TR(Write)QBT_TR[CONTEXT=DiskIOStatsWidget]",
                flush: "QBT_TR(Writeback)QBT_TR[CONTEXT=DiskIOStatsWidget]",
                hash: "QBT_TR(Hash check)QBT_TR[CONTEXT=DiskIOStatsWidget]"
            };
            const job = kinds[device.oldest_running_kind] ?? "QBT_TR(Other)QBT_TR[CONTEXT=DiskIOStatsWidget]";
            const longest = (device.oldest_running_us < 0) ? "—" : `${job} · ${duration(device.oldest_running_us)}`;
            const limits = [(device.concurrency_limit > 0)
                ? "QBT_TR(Concurrent jobs: up to %1)QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", device.concurrency_limit)
                : "QBT_TR(Shared I/O threads)QBT_TR[CONTEXT=DiskIOStatsWidget]"];
            if (device.hash_limit > 0)
                limits.push("QBT_TR(Concurrent hash reads: up to %1)QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", device.hash_limit));
            if (device.write_limited)
                limits.push("QBT_TR(Pending writes on this disk are limiting downloads.)QBT_TR[CONTEXT=DiskIOStatsWidget]");
            set("diskDetailTitle", "QBT_TR(Job details · %1)QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", () => deviceName(device)));
            set("diskDetails", [
                "QBT_TR(Running: %1)QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", describeJobs(device.running)),
                "QBT_TR(Queued: %1)QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", describeJobs(device.queued)),
                "QBT_TR(Longest running: %1)QBT_TR[CONTEXT=DiskIOStatsWidget]".replace("%1", longest)
            ].join("　") + "\n" + limits.join(" · "));
        };
        for (const [index, device] of stats.devices.entries()) {
            const row = body.rows[index] ?? body.insertRow();
            if (!row.cells.length) {
                row.insertCell().append(document.createElement("button"));
                for (let i = 1; i < 8; ++i)
                    row.insertCell();
            }
            row.dataset.id = device.id;
            row.onclick = () => select(device);
            row.querySelector("button").textContent = deviceName(device);
            const running = jobCount(device.running);
            row.cells[1].textContent = (device.concurrency_limit > 0) ? `${running} / ${device.concurrency_limit}` : running;
            row.cells[2].textContent = jobCount(device.queued);
            row.cells[3].textContent = duration(device.oldest_queued_us);
            row.cells[4].textContent = unit(device.pending_write_bytes, false);
            row.cells[5].textContent = rate(device.read_rate);
            row.cells[6].textContent = rate(device.write_rate);
            row.cells[7].textContent = deviceState(device);
        }
        while (body.rows.length > stats.devices.length)
            body.deleteRow(-1);
        select(stats.devices.find(device => device.id === body.dataset.selected) ?? stats.devices[0]);
    };

    const setupDiskStats = (root) => {
        const tabs = root.querySelector("#statisticsTabs");
        const overview = root.querySelector("#statisticsOverview");
        const performance = root.querySelector("#diskPerformance");
        const overviewTab = root.querySelector("#overviewTab");
        const diskTab = root.querySelector("#diskTab");
        const enabled = statistics.hasDiskStats;
        tabs.hidden = !enabled;
        root.querySelector("#legacyPerformance").hidden = enabled;
        root.querySelector("#ReadCacheHits").closest("tr").hidden = enabled;
        let timer;
        let inProgress = false;
        const refresh = async () => {
            if (!root.isConnected || performance.hidden || inProgress)
                return;
            inProgress = true;
            const error = root.querySelector("#diskStatsError");
            try {
                const response = await fetch("api/v2/transfer/diskIOStats", { cache: "no-store" });
                if (!response.ok)
                    throw new Error(response.statusText);
                const stats = await response.json();
                if (root.isConnected && !performance.hidden) {
                    error.hidden = Boolean(stats.backend);
                    if (stats.backend)
                        renderDiskStats(stats);
                }
            }
            catch {
                error.hidden = false;
            }
            finally {
                inProgress = false;
                root.querySelector("#diskSnapshot").hidden = !error.hidden;
                if (root.isConnected && !performance.hidden)
                    timer = setTimeout(refresh, 1000);
            }
        };
        const showPerformance = (show) => {
            clearTimeout(timer);
            overview.hidden = show;
            performance.hidden = !show;
            overviewTab.setAttribute("aria-pressed", (!show).toString());
            diskTab.setAttribute("aria-pressed", show.toString());
            if (show)
                refresh();
        };
        overviewTab.onclick = () => showPerformance(false);
        diskTab.onclick = () => showPerformance(true);
        showPerformance(enabled);
    };

    const render = () => {
        const root = document.getElementById("statisticsContent");
        if (!root)
            return;
        if (root.dataset.diskStats !== String(statistics.hasDiskStats)) {
            root.dataset.diskStats = String(statistics.hasDiskStats);
            setupDiskStats(root);
        }

        document.getElementById("AlltimeDL").textContent = window.qBittorrent.Misc.friendlyUnit(statistics.alltimeDL, false);
        document.getElementById("AlltimeUL").textContent = window.qBittorrent.Misc.friendlyUnit(statistics.alltimeUL, false);
        document.getElementById("TotalWastedSession").textContent = window.qBittorrent.Misc.friendlyUnit(statistics.totalWastedSession, false);
        document.getElementById("GlobalRatio").textContent = statistics.globalRatio;
        document.getElementById("TotalPeerConnections").textContent = statistics.totalPeerConnections;
        document.getElementById("ReadCacheHits").textContent = `${statistics.readCacheHits}%`;
        document.getElementById("TotalBuffersSize").textContent = window.qBittorrent.Misc.friendlyUnit(statistics.totalBuffersSize, false);
        document.getElementById("WriteCacheOverload").textContent = `${statistics.writeCacheOverload}%`;
        document.getElementById("ReadCacheOverload").textContent = `${statistics.readCacheOverload}%`;
        document.getElementById("QueuedIOJobs").textContent = statistics.queuedIOJobs;
        document.getElementById("AverageTimeInQueue").textContent = `${statistics.averageTimeInQueue} μs`;
        document.getElementById("TotalQueuedSize").textContent = window.qBittorrent.Misc.friendlyUnit(statistics.totalQueuedSize, false);
        document.getElementById("RequestLatency").textContent = `${statistics.requestLatency} μs`;
        // Tracker statistics
        document.getElementById("queuedTrackerAnnounces").textContent = statistics.queuedTrackerAnnounces;
    };

    return exports();
})();
Object.freeze(window.qBittorrent.Statistics);
