/*LICENCE
    This file is part of Katalog

    Copyright (C) 2020, the Katalog Development team

    Author: Stephane Couturier (Symbioxy)

    Katalog is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    Katalog is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with Katalog; if not, write to the Free Software
    Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
*/
/*FILE DESCRIPTION
/////////////////////////////////////////////////////////////////////////////
// Application: Katalog
// File Name:   backupjob.cpp
// Purpose:     Pre-flight space check for backup/archive operations
// Description: Implements evaluateBackupSpace(), which computes whether the
//              target filesystem has sufficient space before a run begins.
// Author:      Stephane Couturier
/////////////////////////////////////////////////////////////////////////////
*/

#include "backupjob.h"

#include <QDir>
#include <QFileInfo>

QString fullHierarchyFolder(const QString &absoluteFolder)
{
    QString path = QDir::fromNativeSeparators(absoluteFolder);
    // Windows drive "X:" -> folder "X"
    if (path.size() >= 2 && path.at(1) == QLatin1Char(':') && path.at(0).isLetter())
        path = path.left(1) + path.mid(2);
    while (path.startsWith(QLatin1Char('/')))
        path.remove(0, 1);
    while (path.endsWith(QLatin1Char('/')))
        path.chop(1);
    return path;
}

QDateTime catalogFileDate(const QString &dateText)
{
    QDateTime date = QDateTime::fromString(dateText, QStringLiteral("yyyy/MM/dd hh:mm:ss"));
    if (!date.isValid())
        date = QDateTime::fromString(dateText, Qt::ISODate);
    return date;
}

QString flatRenamedFileName(const QString &fileName, const QDateTime &sourceDate, int attempt)
{
    const QFileInfo fi(fileName);
    const QString   ext  = fi.suffix();
    QString         stem = fi.completeBaseName() + QLatin1Char('_')
                           + sourceDate.toString(QStringLiteral("yyyyMMdd-HHmmss"));
    if (attempt > 1)
        stem += QLatin1Char('_') + QString::number(attempt);
    return ext.isEmpty() ? stem : stem + QLatin1Char('.') + ext;
}

BackupSpaceCheck evaluateBackupSpace(
    qint64 availableBytes,
    const QList<DifferenceFileEntry> &filesToCopy,
    const QList<DifferenceFileEntry> &fileConflicts,
    ConflictMode conflictMode,
    qint64 lowThreshold)
{
    BackupSpaceCheck result;
    result.available = availableBytes;

    for (const DifferenceFileEntry &e : filesToCopy)
        result.required += e.fileSize;

    // RenameOldest: the old target file is renamed and kept, so the new copy
    // and the renamed copy both consume space simultaneously.
    if (conflictMode == ConflictMode::RenameOldest)
        for (const DifferenceFileEntry &e : fileConflicts)
            result.required += e.fileSize;

    if (availableBytes < 0) {
        result.status = BackupSpaceStatus::Unknown;
        return result;
    }

    if (availableBytes < result.required)
        result.status = BackupSpaceStatus::Insufficient;
    else if (availableBytes - result.required < lowThreshold)
        result.status = BackupSpaceStatus::Low;
    else
        result.status = BackupSpaceStatus::OK;

    return result;
}
