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
// File Name:   filesview.cpp
// Purpose:     QSortFilterProxyModel wrapper for file list models
// Description: Provides intelligent sorting (numeric size, merged metadata)
//              for both SearchSync and ExploreFilesModel.
// Author:      Stephane Couturier
/////////////////////////////////////////////////////////////////////////////
*/
#include "filesview.h"
#include "core/filemetadata.h"

#include <algorithm>

FilesView::FilesView(QObject *parent)
    : QSortFilterProxyModel(parent)
{
}

void FilesView::setCaseSensitive(bool v)
{
    if (m_caseSensitive == v) return;
    m_caseSensitive = v;
    invalidate();
}

void FilesView::sort(int column, int order)
{
    QSortFilterProxyModel::sort(column, Qt::SortOrder(order));
    // QML TableView doesn't reliably respond to layoutChanged from a proxy;
    // a modelReset guarantees the view re-reads all cells in the new sorted order.
    beginResetModel();
    endResetModel();
}

bool FilesView::lessThan(const QModelIndex &left, const QModelIndex &right) const
{
    const int col = left.column();

    // Column 1: file size — numeric sort on raw qint64
    if (col == 1) {
        qint64 l = sourceModel()->data(left).toLongLong();
        qint64 r = sourceModel()->data(right).toLongLong();
        return l < r;
    }

    // Search model merged metadata columns
    if (col == 10) { // Width (image + video merged)
        int l = FileMetadata::mergeMetadataValue(
            sourceModel()->data(sourceModel()->index(left.row(),  10)),
            sourceModel()->data(sourceModel()->index(left.row(),  13)));
        int r = FileMetadata::mergeMetadataValue(
            sourceModel()->data(sourceModel()->index(right.row(), 10)),
            sourceModel()->data(sourceModel()->index(right.row(), 13)));
        return l < r;
    }
    if (col == 11) { // Height (image + video merged)
        int l = FileMetadata::mergeMetadataValue(
            sourceModel()->data(sourceModel()->index(left.row(),  11)),
            sourceModel()->data(sourceModel()->index(left.row(),  14)));
        int r = FileMetadata::mergeMetadataValue(
            sourceModel()->data(sourceModel()->index(right.row(), 11)),
            sourceModel()->data(sourceModel()->index(right.row(), 14)));
        return l < r;
    }
    if (col == 12) { // Duration (video + audio merged)
        int l = FileMetadata::mergeMetadataValue(
            sourceModel()->data(sourceModel()->index(left.row(),  12)),
            sourceModel()->data(sourceModel()->index(left.row(),  15)));
        int r = FileMetadata::mergeMetadataValue(
            sourceModel()->data(sourceModel()->index(right.row(), 12)),
            sourceModel()->data(sourceModel()->index(right.row(), 15)));
        return l < r;
    }

    // All other columns: case-insensitive string sort by default
    QVariant lData = sourceModel()->data(left);
    QVariant rData = sourceModel()->data(right);
    if (lData.typeId() == QMetaType::QString && rData.typeId() == QMetaType::QString) {
        Qt::CaseSensitivity cs = m_caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
        return QString::compare(lData.toString(), rData.toString(), cs) < 0;
    }

    return QSortFilterProxyModel::lessThan(left, right);
}

// Columns of the source model (core/search.cpp Search::data): 0 is the file
// name, 5 the catalog ID. Named here rather than repeated as bare numbers.
namespace {
constexpr int ColumnFileName  = 0;
constexpr int ColumnCatalogId = 5;
}

// Qt 6.10 replaces invalidateFilter() with a begin/end pair.
void FilesView::aboutToChangeFilter()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
#endif
}

void FilesView::filterChanged()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    invalidateFilter();
#endif
    if (!m_tickedRows.isEmpty())
        emit tickedChanged();   // how many are hidden may have changed (SRS-F28)
}

void FilesView::setNameFilter(const QString &text)
{
    if (m_nameFilter == text)
        return;
    aboutToChangeFilter();
    m_nameFilter = text;
    filterChanged();
}

QList<int> FilesView::hiddenCatalogs() const
{
    return QList<int>(m_hiddenCatalogs.cbegin(), m_hiddenCatalogs.cend());
}

// Unticks or re-ticks one catalog (SRF-F5).
void FilesView::toggleCatalogHidden(int catalogId)
{
    aboutToChangeFilter();
    if (m_hiddenCatalogs.contains(catalogId))
        m_hiddenCatalogs.remove(catalogId);
    else
        m_hiddenCatalogs.insert(catalogId);
    filterChanged();
}

// "All" passes an empty list, "None" every listed catalog (SRF-F11).
void FilesView::setHiddenCatalogs(const QList<int> &catalogIds)
{
    const QSet<int> hidden(catalogIds.cbegin(), catalogIds.cend());
    if (hidden == m_hiddenCatalogs)
        return;
    aboutToChangeFilter();
    m_hiddenCatalogs = hidden;
    filterChanged();
}

// Called when new results arrive: a filter left over from the previous search
// would silently hide rows of the new one, which reads as results missing
// rather than as a filter being active (SRF-F7).
void FilesView::clearFilters()
{
    if (m_nameFilter.isEmpty() && m_hiddenCatalogs.isEmpty())
        return;
    aboutToChangeFilter();
    m_nameFilter.clear();
    m_hiddenCatalogs.clear();
    filterChanged();
}

// The two filters stack: a row must satisfy both to be shown (SRF-F6). The file
// name match is a case-insensitive substring - deliberately not the sort's
// case-sensitivity setting, which is about ordering, not about matching.
bool FilesView::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    if (m_nameFilter.isEmpty() && m_hiddenCatalogs.isEmpty())
        return true;

    const QAbstractItemModel *src = sourceModel();
    if (!src)
        return true;

    // The row's catalog must still be ticked (SRF-F5/F6).
    if (!m_hiddenCatalogs.isEmpty()) {
        const int catalogId = src->index(sourceRow, ColumnCatalogId, sourceParent)
                                  .data(Qt::DisplayRole).toInt();
        if (m_hiddenCatalogs.contains(catalogId))
            return false;
    }

    if (!m_nameFilter.isEmpty()) {
        const QString name = src->index(sourceRow, ColumnFileName, sourceParent)
                                 .data(Qt::DisplayRole).toString();
        if (!name.contains(m_nameFilter, Qt::CaseInsensitive))
            return false;
    }

    return true;
}

// New results replace the rows the ticks point to (SRS-F27). Cleared when the reset
// starts and when it ends, as rows can still be clicked while a search runs. The view
// re-reads every cell after a reset, so no dataChanged is needed.
void FilesView::setSourceModel(QAbstractItemModel *model)
{
    QSortFilterProxyModel::setSourceModel(model);
    if (!model)
        return;
    const auto forgetTicked = [this]() {
        if (m_tickedRows.isEmpty())
            return;
        m_tickedRows.clear();
        emit tickedChanged();
    };
    connect(model, &QAbstractItemModel::modelAboutToBeReset, this, forgetTicked);
    connect(model, &QAbstractItemModel::modelReset,          this, forgetTicked);
}

QVariant FilesView::data(const QModelIndex &index, int role) const
{
    if (role == TickedRole)
        return index.isValid() && m_tickedRows.contains(mapToSource(index).row());
    return QSortFilterProxyModel::data(index, role);
}

QHash<int, QByteArray> FilesView::roleNames() const
{
    QHash<int, QByteArray> roles = QSortFilterProxyModel::roleNames();
    roles.insert(TickedRole, QByteArrayLiteral("ticked"));
    return roles;
}

void FilesView::toggleTicked(int proxyRow)
{
    const QModelIndex first = index(proxyRow, 0);
    if (!first.isValid())
        return;
    const int sourceRow = mapToSource(first).row();
    if (!m_tickedRows.remove(sourceRow))
        m_tickedRows.insert(sourceRow);
    emit dataChanged(first, index(proxyRow, columnCount() - 1), {TickedRole});
    emit tickedChanged();
}

void FilesView::tickShown()
{
    const int rows = rowCount();
    if (rows == 0)
        return;
    for (int row = 0; row < rows; ++row)
        m_tickedRows.insert(mapToSource(index(row, 0)).row());
    emit dataChanged(index(0, 0), index(rows - 1, columnCount() - 1), {TickedRole});
    emit tickedChanged();
}

void FilesView::clearTicked()
{
    if (m_tickedRows.isEmpty())
        return;
    m_tickedRows.clear();
    if (rowCount() > 0)
        emit dataChanged(index(0, 0), index(rowCount() - 1, columnCount() - 1), {TickedRole});
    emit tickedChanged();
}

int FilesView::hiddenTickedCount() const
{
    if (m_nameFilter.isEmpty() && m_hiddenCatalogs.isEmpty())
        return 0;
    return int(std::count_if(m_tickedRows.cbegin(), m_tickedRows.cend(), [this](int row) {
        return !filterAcceptsRow(row, QModelIndex());
    }));
}

void FilesView::setTickedSourceRows(const QList<int> &rows)
{
    m_tickedRows = QSet<int>(rows.cbegin(), rows.cend());
    if (rowCount() > 0)
        emit dataChanged(index(0, 0), index(rowCount() - 1, columnCount() - 1), {TickedRole});
    emit tickedChanged();
}

QList<int> FilesView::tickedSourceRows() const
{
    QList<int> rows(m_tickedRows.cbegin(), m_tickedRows.cend());
    std::sort(rows.begin(), rows.end());
    return rows;
}
