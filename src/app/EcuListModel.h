#pragma once

#include "scan/EcuInfo.h"

#include <QAbstractListModel>
#include <QtQml/qqmlregistration.h>

class EcuListModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by AppController")
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Role {
        AddressRole = Qt::UserRole + 1,
        RequestAddressRole,
        NameRole,
        HintRole,
        VinRole,
        SourceRole,
        PidCountRole,
        UdsReplyRole,
    };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setEcus(const EcuList &ecus);

signals:
    void countChanged();

private:
    EcuList m_ecus;
};
