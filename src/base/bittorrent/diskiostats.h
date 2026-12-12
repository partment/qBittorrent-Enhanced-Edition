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

#pragma once

#include <QHash>
#include <QList>
#include <QString>

namespace BitTorrent
{
    struct DiskIOStats
    {
        struct Jobs
        {
            int reads = 0;
            int writes = 0;
            int hashes = 0;
            int other = 0;

            int total() const { return reads + writes + hashes + other; }
        };

        struct Device
        {
            QString id;
            QString name;
            QString type;
            Jobs running;
            Jobs queued;
            int concurrencyLimit = 0;
            int hashLimit = 0;
            qint64 oldestQueuedUs = -1;
            qint64 oldestRunningUs = -1;
            QString oldestRunningKind;
            qint64 pendingWriteBytes = 0;
            bool writeLimited = false;
            qint64 readRate = -1;
            qint64 writeRate = -1;
        };

        struct Bytes
        {
            qint64 read = -1;
            qint64 written = -1;
        };

        struct Sample
        {
            qint64 timestampUs = 0;
            qint64 queueTimeUs = 0;
            qint64 jobsStarted = 0;
            QHash<QString, Bytes> bytes;
        };

        void updateRates(Sample sample);

        QString backend;
        int ioBusy = 0;
        int ioLimit = 0;
        int ioConfigured = 0;
        int hashBusy = 0;
        int hashLimit = 0;
        int queuedJobs = 0;
        qint64 pendingWriteBytes = 0;
        qint64 writeLimitBytes = 0;
        bool writeLimited = false;
        qint64 averageQueueTimeUs = -1;
        QList<Device> devices;

    private:
        QList<Sample> m_samples;
    };
}
