#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QSet>
#include <QtQml/qqmlregistration.h>

// One row per supported live parameter. Selected rows are polled; the UI
// shows them as tiles with the current value and a short history graph.
class LiveDataModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by AppController")
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)
public:
    enum Role {
        KeyRole = Qt::UserRole + 1,
        NameRole,
        UnitRole,
        ValueTextRole,
        ValueRole,
        HasValueRole,
        RangeMinRole,
        RangeMaxRole,
        MinTextRole,
        MaxTextRole,
        SelectedRole,
        HistoryRole,
        ErrorRole,
    };

    static constexpr int kHistorySize = 120;

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setSupported(const QList<int> &keys, const QSet<int> &selected);
    void setSelected(int key, bool selected);
    QList<int> selectedKeys() const;
    int selectedCount() const;

    void updateValue(int key, double value);
    void markUnavailable(int key, const QString &reason);

signals:
    void countChanged();
    void selectionChanged();

private:
    struct Row
    {
        int key;
        bool selected = false;
        bool hasValue = false;
        double value = 0.0;
        double min = 0.0;
        double max = 0.0;
        QList<double> history;
        QString error;
    };

    int rowOf(int key) const;

    QList<Row> m_rows;
};
