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
// File Name:   filesview.h
// Purpose:     QSortFilterProxyModel wrapper for file list models
// Description: Provides intelligent sorting (numeric size, merged metadata)
//              for both SearchSync and ExploreFilesModel.
// Author:      Stephane Couturier
/////////////////////////////////////////////////////////////////////////////
*/
#ifndef FILESVIEW_H
#define FILESVIEW_H

#include <QSortFilterProxyModel>
#include <QList>
#include <QSet>
#include <QString>

class FilesView : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit FilesView(QObject *parent = nullptr);

    bool caseSensitive() const { return m_caseSensitive; }
    void setCaseSensitive(bool v);

    // The two footer filters of the Search results page
    // (SpecSearchResultsFilters.md SRF-F2/F5). Both narrow what is displayed and
    // neither re-runs the search: the rows are already in hand.
    QString nameFilter() const { return m_nameFilter; }
    void setNameFilter(const QString &text);
    /** The catalogs unticked by the user. Ticked means shown, and every catalog
     *  starts ticked, so the filter keeps the hidden ones: an EMPTY set shows
     *  every catalog (SRF-F5). */
    QList<int> hiddenCatalogs() const;
    void toggleCatalogHidden(int catalogId);
    void setHiddenCatalogs(const QList<int> &catalogIds);
    void clearFilters();

    // The results ticked for the batch actions (SpecSearchResults.md SRS-F13, F24-F28).
    // Kept as rows of the source model, which only a new search changes, so sorting and
    // filtering leave them alone (SRS-C12).
    static constexpr int TickedRole = Qt::UserRole + 1000;
    void toggleTicked(int proxyRow);
    void tickShown();               // adds every row the filters show
    void clearTicked();
    int  tickedCount() const { return m_tickedRows.size(); }
    int  hiddenTickedCount() const; // ticked rows the filters hide
    QList<int> tickedSourceRows() const;   // ascending
    void setTickedSourceRows(const QList<int> &rows);   // after lines were removed (SRS-F31)

    void setSourceModel(QAbstractItemModel *model) override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Q_INVOKABLE wrapper so QML can call sort(column, Qt.AscendingOrder/Qt.DescendingOrder)
    Q_INVOKABLE void sort(int column, int order = 0);

signals:
    void tickedChanged();   // the ticked rows, or how many of them are hidden

protected:
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    // Called around every change of the filter values below.
    void aboutToChangeFilter();
    void filterChanged();

    bool    m_caseSensitive = false;
    QString   m_nameFilter;
    QSet<int> m_hiddenCatalogs;
    QSet<int> m_tickedRows;
};

#endif // FILESVIEW_H
