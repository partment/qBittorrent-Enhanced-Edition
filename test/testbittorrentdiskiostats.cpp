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

#include <QTest>

#include "base/bittorrent/diskiostats.h"

using namespace Qt::Literals::StringLiterals;
using BitTorrent::DiskIOStats;

class TestDiskIOStats final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(TestDiskIOStats)

public:
    TestDiskIOStats() = default;

private slots:
    void testRates() const
    {
        DiskIOStats stats;
        const QString a = u"device:1"_s;
        const QString b = u"device:2"_s;
        stats.devices.resize(2);
        stats.devices[0].id = a;
        stats.devices[1].id = b;
        stats.updateRates({0, 500, 3, {{a, {100, 200}}, {b, {600, -1}}}});
        QCOMPARE(stats.devices[0].readRate, -1);
        QCOMPARE(stats.averageQueueTimeUs, -1);

        stats.devices.swapItemsAt(0, 1);
        stats.updateRates({500'000, 800, 6, {{a, {100, 250}}, {b, {850, -1}}}});
        QCOMPARE(stats.devices[0].readRate, 500);
        QCOMPARE(stats.devices[0].writeRate, -1);
        QCOMPARE(stats.devices[1].readRate, 0);
        QCOMPARE(stats.devices[1].writeRate, 100);
        QCOMPARE(stats.averageQueueTimeUs, 100);

        stats.updateRates({5'000'000, 1500, 8, {{a, {100, 350}}, {b, {2100, -1}}}});
        QCOMPARE(stats.devices[0].readRate, 300);
        QCOMPARE(stats.devices[1].writeRate, 30);
        QCOMPARE(stats.averageQueueTimeUs, 200);
        stats.updateRates({5'500'000, 1500, 8, {{a, {100, 350}}, {b, {2100, -1}}}});
        QCOMPARE(stats.devices[0].readRate, 250);
        QCOMPARE(stats.averageQueueTimeUs, 350);
    }

    void testCounterResetAndRemoval() const
    {
        DiskIOStats stats;
        const QString id = u"disk"_s;
        stats.devices.resize(1);
        stats.devices[0].id = id;
        stats.updateRates({0, 100, 10, {{id, {100, 10}}}});
        stats.updateRates({1'000'000, 1, 1, {{id, {0, 20}}}});
        QCOMPARE(stats.devices[0].readRate, -1);
        QCOMPARE(stats.devices[0].writeRate, 10);
        QCOMPARE(stats.averageQueueTimeUs, -1);
        stats.updateRates({2'000'000, 201, 11, {{id, {500, 30}}}});
        QCOMPARE(stats.devices[0].readRate, 500);
        QCOMPARE(stats.averageQueueTimeUs, 20);
        stats.devices.clear();
        stats.updateRates({3'000'000, -1, -1, {}});
        stats.devices.resize(1);
        stats.devices[0].id = id;
        stats.updateRates({4'000'000, 400, 16, {{id, {900, 0}}}});
        QCOMPARE(stats.devices[0].readRate, -1);
        QCOMPARE(stats.averageQueueTimeUs, -1);
        stats.updateRates({10'000'000, 400, 16, {{id, {1500, 0}}}});
        QCOMPARE(stats.devices[0].readRate, 100);
        QCOMPARE(stats.averageQueueTimeUs, -1);
    }
};

QTEST_APPLESS_MAIN(TestDiskIOStats)
#include "testbittorrentdiskiostats.moc"
