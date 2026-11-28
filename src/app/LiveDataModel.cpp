#include "LiveDataModel.h"

#include "live/Pids.h"

int LiveDataModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QVariant LiveDataModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const Row &r = m_rows.at(index.row());
    const pids::PidDef *def = pids::find(r.key);
    if (!def)
        return {};

    switch (role) {
    case KeyRole:
        return r.key;
    case NameRole:
        return def->name;
    case UnitRole:
        return def->unit;
    case ValueTextRole:
        return r.hasValue ? pids::format(*def, r.value) : QStringLiteral("–");
    case ValueRole:
        return r.value;
    case HasValueRole:
        return r.hasValue;
    case RangeMinRole:
        return def->rangeMin;
    case RangeMaxRole:
        return def->rangeMax;
    case MinTextRole:
        return r.hasValue ? pids::format(*def, r.min) : QString();
    case MaxTextRole:
        return r.hasValue ? pids::format(*def, r.max) : QString();
    case SelectedRole:
        return r.selected;
    case HistoryRole: {
        QVariantList list;
        list.reserve(r.history.size());
        for (double v : r.history)
            list << v;
        return list;
    }
    case ErrorRole:
        return r.error;
    default:
        return {};
    }
}

QHash<int, QByteArray> LiveDataModel::roleNames() const
{
    return {
        {KeyRole, "key"},           {NameRole, "name"},         {UnitRole, "unit"},
        {ValueTextRole, "valueText"}, {ValueRole, "value"},     {HasValueRole, "hasValue"},
        {RangeMinRole, "rangeMin"}, {RangeMaxRole, "rangeMax"}, {MinTextRole, "minText"},
        {MaxTextRole, "maxText"},   {SelectedRole, "selected"}, {HistoryRole, "history"},
        {ErrorRole, "error"},
    };
}

void LiveDataModel::setSupported(const QList<int> &keys, const QSet<int> &selected)
{
    beginResetModel();
    m_rows.clear();
    for (int key : keys) {
        Row r;
        r.key = key;
        r.selected = selected.contains(key);
        m_rows.append(r);
    }
    endResetModel();
    emit countChanged();
    emit selectionChanged();
}

void LiveDataModel::setSelected(int key, bool selected)
{
    const int row = rowOf(key);
    if (row < 0 || m_rows[row].selected == selected)
        return;
    m_rows[row].selected = selected;
    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx, {SelectedRole});
    emit selectionChanged();
}

QList<int> LiveDataModel::selectedKeys() const
{
    QList<int> keys;
    for (const Row &r : m_rows) {
        if (r.selected)
            keys << r.key;
    }
    return keys;
}

int LiveDataModel::selectedCount() const
{
    return int(selectedKeys().size());
}

void LiveDataModel::updateValue(int key, double value)
{
    const int row = rowOf(key);
    if (row < 0)
        return;
    Row &r = m_rows[row];
    if (!r.hasValue) {
        r.min = r.max = value;
    } else {
        r.min = std::min(r.min, value);
        r.max = std::max(r.max, value);
    }
    r.hasValue = true;
    r.value = value;
    r.error.clear();
    r.history.append(value);
    if (r.history.size() > kHistorySize)
        r.history.removeFirst();
    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx,
                     {ValueTextRole, ValueRole, HasValueRole, MinTextRole, MaxTextRole,
                      HistoryRole, ErrorRole});
}

void LiveDataModel::markUnavailable(int key, const QString &reason)
{
    const int row = rowOf(key);
    if (row < 0 || m_rows[row].error == reason)
        return;
    m_rows[row].error = reason;
    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx, {ErrorRole});
}

int LiveDataModel::rowOf(int key) const
{
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows[i].key == key)
            return i;
    }
    return -1;
}
