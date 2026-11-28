#include "EcuListModel.h"

int EcuListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_ecus.size());
}

QVariant EcuListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_ecus.size())
        return {};
    const EcuInfo &e = m_ecus.at(index.row());
    switch (role) {
    case AddressRole:
        return e.address;
    case RequestAddressRole:
        return e.requestAddress;
    case NameRole:
        return e.name;
    case HintRole:
        return e.hint;
    case VinRole:
        return e.vin;
    case SourceRole: {
        QStringList parts;
        if (e.sources & EcuInfo::Obd)
            parts << QStringLiteral("OBD-II");
        if (e.sources & EcuInfo::UdsProbe)
            parts << QStringLiteral("UDS");
        return parts.join(QStringLiteral(" + "));
    }
    case PidCountRole:
        return e.supportedPids0120;
    case UdsReplyRole:
        return e.udsReply;
    default:
        return {};
    }
}

QHash<int, QByteArray> EcuListModel::roleNames() const
{
    return {
        {AddressRole, "address"}, {RequestAddressRole, "requestAddress"},
        {NameRole, "name"},       {HintRole, "hint"},
        {VinRole, "vin"},         {SourceRole, "source"},
        {PidCountRole, "pidCount"}, {UdsReplyRole, "udsReply"},
    };
}

void EcuListModel::setEcus(const EcuList &ecus)
{
    beginResetModel();
    m_ecus = ecus;
    endResetModel();
    emit countChanged();
}
