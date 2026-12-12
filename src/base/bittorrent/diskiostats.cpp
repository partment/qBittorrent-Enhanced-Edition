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

#include "diskiostats.h"

#include <utility>

void BitTorrent::DiskIOStats::updateRates(Sample sample)
{
    // Use elapsed time, since the session refresh interval is configurable.
    if (!m_samples.isEmpty() && (sample.timestampUs <= m_samples.last().timestampUs))
        m_samples.clear();
    // Keep at least one baseline when refreshes are more than five seconds apart.
    while ((m_samples.size() > 1) && ((sample.timestampUs - m_samples.first().timestampUs) > 5'000'000))
        m_samples.removeFirst();

    averageQueueTimeUs = -1;
    if ((sample.jobsStarted >= 0) && (sample.queueTimeUs >= 0))
    {
        qint64 queueTime = sample.queueTimeUs;
        qint64 started = sample.jobsStarted;
        for (auto it = m_samples.crbegin(); it != m_samples.crend(); ++it)
        {
            if ((it->queueTimeUs < 0) || (it->jobsStarted < 0)
                || (it->jobsStarted > started) || (it->queueTimeUs > queueTime))
                break;
            queueTime = it->queueTimeUs;
            started = it->jobsStarted;
        }
        if (sample.jobsStarted > started)
            averageQueueTimeUs = (sample.queueTimeUs - queueTime) / (sample.jobsStarted - started);
    }

    for (Device &device : devices)
    {
        // Only use consecutive samples from this device, even if it reappears with the same ID.
        const Bytes current = sample.bytes.value(device.id);
        const auto rate = [&](qint64 Bytes::*counter) -> qint64
        {
            const qint64 value = current.*counter;
            qint64 previous = value;
            qint64 elapsed = 0;
            for (auto it = m_samples.crbegin(); it != m_samples.crend(); ++it)
            {
                const qint64 bytes = it->bytes.value(device.id).*counter;
                if ((bytes < 0) || (bytes > previous))
                    break;
                previous = bytes;
                elapsed = sample.timestampUs - it->timestampUs;
            }
            return (elapsed > 0) ? static_cast<qint64>(static_cast<double>(value - previous) * 1e6 / static_cast<double>(elapsed)) : -1;
        };
        device.readRate = rate(&Bytes::read);
        device.writeRate = rate(&Bytes::written);
    }
    m_samples.append(std::move(sample));
}
