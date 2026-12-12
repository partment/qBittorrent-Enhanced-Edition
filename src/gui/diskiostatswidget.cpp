/*
 * Bittorrent Client using Qt and libtorrent.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * In addition, as a special exception, the copyright holders give permission to
 * link this program with the OpenSSL project's "OpenSSL" library (or with
 * modified versions of it that use the same license as the "OpenSSL" library),
 * and distribute the linked executables. You must obey the GNU General Public
 * License in all respects for all of the code used other than "OpenSSL".  If you
 * modify file(s), you may extend this exception to your version of the file(s),
 * but you are not obligated to do so. If you do not wish to do so, delete this
 * exception statement from your version.
 */

#include "diskiostatswidget.h"

#include <utility>

#include <QHeaderView>
#include <QSignalBlocker>

#include "base/bittorrent/sessionstatus.h"
#include "base/global.h"
#include "base/utils/misc.h"
#include "base/utils/string.h"
#include "ui_diskiostatswidget.h"
#include "uithememanager.h"

using BitTorrent::DiskIOStats;

namespace
{
    enum Column { Disk, Running, Queued, Wait, Pending, ReadRate, WriteRate, Status };

    QString duration(const qint64 us)
    {
        if (us < 0)
            return u"—"_s;
        if (us < 1000)
            return u"%1 μs"_s.arg(us);
        if (us < 1'000'000)
            return u"%1 ms"_s.arg(Utils::String::fromDouble(static_cast<double>(us) / 1000, 1));
        return u"%1 s"_s.arg(Utils::String::fromDouble(static_cast<double>(us) / 1e6, 1));
    }

    QString deviceName(const DiskIOStats::Device &device)
    {
        QString name = (device.name == device.id) ? QString() : device.name;
        if (device.id.startsWith(u"device:"))
        {
            const QString disk = DiskIOStatsWidget::tr("Disk %1").arg(device.id.sliced(7).section(u'/', -1));
            name = name.isEmpty() ? disk : (name + u"  " + disk);
        }
        if (name.isEmpty())
            name = device.id;
        if ((device.type == u"hdd") || (device.type == u"ssd"))
            return u"%1 (%2)"_s.arg(name, device.type.toUpper());
        if (device.type == u"remote")
            return DiskIOStatsWidget::tr("%1 (remote)").arg(name);
        return name;
    }

    QString describeJobs(const DiskIOStats::Jobs &jobs)
    {
        QStringList counts;
        if (jobs.reads > 0)
            counts << DiskIOStatsWidget::tr("Reads %1").arg(jobs.reads);
        if (jobs.writes > 0)
            counts << DiskIOStatsWidget::tr("Writes %1").arg(jobs.writes);
        if (jobs.hashes > 0)
            counts << DiskIOStatsWidget::tr("Hash checks %1").arg(jobs.hashes);
        if (jobs.other > 0)
            counts << DiskIOStatsWidget::tr("Other %1").arg(jobs.other);
        return counts.isEmpty() ? DiskIOStatsWidget::tr("None") : counts.join(u", "_s);
    }

    QString jobName(const QString &kind)
    {
        if (kind == u"read") return DiskIOStatsWidget::tr("Read");
        if (kind == u"write") return DiskIOStatsWidget::tr("Write");
        if (kind == u"flush") return DiskIOStatsWidget::tr("Writeback");
        if (kind == u"hash") return DiskIOStatsWidget::tr("Hash check");
        return DiskIOStatsWidget::tr("Other");
    }

    QString deviceState(const DiskIOStats::Device &device)
    {
        if (device.writeLimited) return DiskIOStatsWidget::tr("Write limit reached");
        if ((device.running.reads > 0) && (device.running.writes > 0)) return DiskIOStatsWidget::tr("Reading and writing");
        if (device.running.writes > 0) return DiskIOStatsWidget::tr("Writing");
        if (device.running.reads > 0) return DiskIOStatsWidget::tr("Reading");
        if (device.running.hashes > 0) return DiskIOStatsWidget::tr("Hashing");
        if (device.running.other > 0) return DiskIOStatsWidget::tr("Busy");
        if (device.queued.total() > 0) return DiskIOStatsWidget::tr("Waiting");
        if (device.pendingWriteBytes > 0) return DiskIOStatsWidget::tr("Pending writes");
        return DiskIOStatsWidget::tr("Idle");
    }
}

DiskIOStatsWidget::DiskIOStatsWidget(QWidget *parent)
    : QWidget(parent)
    , m_ui {std::make_unique<Ui::DiskIOStatsWidget>()}
{
    m_ui->setupUi(this);
    m_ui->poolLayout->setHorizontalSpacing(24);
    m_ui->latencyLayout->setHorizontalSpacing(24);
    QTreeWidget *tree = m_ui->devices;
    tree->header()->setStretchLastSection(false);
    tree->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    tree->header()->setSectionResizeMode(Disk, QHeaderView::ResizeMode::Stretch);
    tree->header()->setMinimumSectionSize(fontMetrics().horizontalAdvance(u"000000000"_s) + 8);
    tree->setMinimumHeight((fontMetrics().height() * 5) + tree->header()->sizeHint().height());
    tree->headerItem()->setToolTip(Running, tr("Current jobs and the per-disk limit, if any. A batch of reads uses one slot."));
    tree->headerItem()->setToolTip(Wait, tr("Time spent waiting by the oldest job still in the queue."));
    tree->headerItem()->setToolTip(Pending, tr("Data accepted but not yet written, including cached blocks."));
    connect(tree, &QTreeWidget::currentItemChanged, this, &DiskIOStatsWidget::updateDetails);
}

DiskIOStatsWidget::~DiskIOStatsWidget() = default;

void DiskIOStatsWidget::refresh(const DiskIOStats &stats, const BitTorrent::SessionStatus &session, const qint64 latencyUs)
{
    m_ui->pool->setTitle(tr("Disk I/O · %1 · Devices: %2").arg(stats.backend).arg(stats.devices.size()));
    QString threads = u"%1 / %2"_s.arg(stats.ioBusy).arg(stats.ioLimit);
    if (stats.ioConfigured != stats.ioLimit)
        threads += tr(" (configured %1)").arg(stats.ioConfigured);
    m_ui->ioThreads->setText(threads);
    m_ui->hashThreads->setText((stats.hashLimit > 0) ? u"%1 / %2"_s.arg(stats.hashBusy).arg(stats.hashLimit) : tr("Shared"));
    m_ui->queuedJobs->setText(QString::number(stats.queuedJobs));
    const QString pending = u"%1 / %2"_s.arg(Utils::Misc::friendlyUnit(stats.pendingWriteBytes), Utils::Misc::friendlyUnit(stats.writeLimitBytes));
    m_ui->pendingBytes->setText(stats.writeLimited ? tr("%1 (global limit reached)").arg(pending) : pending);
    const auto peers = [&session](const qint64 waiting)
    {
        const qreal percent = (session.peersCount > 0)
                ? (100.0 * static_cast<qreal>(waiting) / static_cast<qreal>(session.peersCount)) : 0;
        return u"%1 / %2 (%3%)"_s.arg(waiting).arg(session.peersCount).arg(Utils::String::fromDouble(percent, 1));
    };
    m_ui->writePeers->setText(peers(session.diskWriteQueue));
    m_ui->readPeers->setText(peers(session.diskReadQueue));
    m_ui->queueTime->setText(duration(stats.averageQueueTimeUs));
    m_ui->peerLatency->setText(duration(latencyUs));

    QTreeWidget *tree = m_ui->devices;
    const QSignalBlocker blocker {tree};
    const QString selected = tree->currentItem() ? tree->currentItem()->data(Disk, Qt::UserRole).toString() : QString();
    m_devices = stats.devices;
    QTreeWidgetItem *current = nullptr;
    const auto *theme = UIThemeManager::instance();
    int row = 0;
    for (const auto &device : std::as_const(m_devices))
    {
        QTreeWidgetItem *item = tree->topLevelItem(row++);
        if (!item)
        {
            item = new QTreeWidgetItem(tree);
            item->setSizeHint(Disk, QSize(150, fontMetrics().height() + 10));
            for (int column = Running; column < Status; ++column)
                item->setTextAlignment(column, Qt::AlignRight | Qt::AlignVCenter);
        }
        if (device.id == selected)
            current = item;
        item->setData(Disk, Qt::UserRole, device.id);
        item->setText(Disk, deviceName(device));
        item->setToolTip(Disk, u"<qt>%1</qt>"_s.arg(item->text(Disk).toHtmlEscaped()));
        item->setText(Running, (device.concurrencyLimit > 0)
                ? u"%1 / %2"_s.arg(device.running.total()).arg(device.concurrencyLimit) : QString::number(device.running.total()));
        item->setText(Queued, QString::number(device.queued.total()));
        item->setText(Wait, duration(device.oldestQueuedUs));
        item->setText(Pending, Utils::Misc::friendlyUnit(device.pendingWriteBytes));
        item->setText(ReadRate, (device.readRate >= 0) ? Utils::Misc::friendlyUnit(device.readRate, true) : u"—"_s);
        item->setText(WriteRate, (device.writeRate >= 0) ? Utils::Misc::friendlyUnit(device.writeRate, true) : u"—"_s);
        item->setText(Status, deviceState(device));
        if (device.writeLimited)
            item->setIcon(Status, theme->getIcon(u"dialog-warning"_s));
        else if (device.running.writes > 0)
            item->setIcon(Status, theme->getIcon(u"download"_s));
        else if (device.running.reads > 0)
            item->setIcon(Status, theme->getIcon(u"upload"_s));
        else
            item->setIcon(Status, {});
    }
    while (tree->topLevelItemCount() > row)
        delete tree->takeTopLevelItem(row);
    if (!current)
        current = tree->topLevelItem(0);
    if (tree->currentItem() != current)
        tree->setCurrentItem(current);
    updateDetails();
}

void DiskIOStatsWidget::updateDetails()
{
    const int row = m_ui->devices->currentIndex().row();
    if ((row < 0) || (row >= m_devices.size()))
    {
        m_ui->details->setTitle(tr("Job details"));
        m_ui->running->setText(tr("No active disks"));
        m_ui->queued->clear();
        m_ui->oldest->clear();
        m_ui->limits->clear();
        return;
    }
    const auto &device = m_devices.at(row);
    m_ui->details->setTitle(tr("Job details · %1").arg(deviceName(device).replace(u'&', u"&&"_s)));
    m_ui->running->setText(tr("Running: %1").arg(describeJobs(device.running)));
    m_ui->queued->setText(tr("Queued: %1").arg(describeJobs(device.queued)));
    const QString longest = (device.oldestRunningUs >= 0)
            ? u"%1 · %2"_s.arg(jobName(device.oldestRunningKind), duration(device.oldestRunningUs)) : u"—"_s;
    m_ui->oldest->setText(tr("Longest running: %1").arg(longest));
    QStringList limits;
    if (device.concurrencyLimit > 0)
        limits << tr("Concurrent jobs: up to %1").arg(device.concurrencyLimit);
    else
        limits << tr("Shared I/O threads");
    if (device.hashLimit > 0)
        limits << tr("Concurrent hash reads: up to %1").arg(device.hashLimit);
    if (device.writeLimited)
        limits << tr("Pending writes on this disk are limiting downloads.");
    m_ui->limits->setText(limits.join(u" · "_s));
}
