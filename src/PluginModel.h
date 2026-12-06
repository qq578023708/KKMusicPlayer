#pragma once

#include <QAbstractListModel>
#include <QStringList>

class PluginHost;

class PluginModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ itemCount NOTIFY modelChanged)

public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        NameRole,
        CapabilitiesRole,
        EnabledRole,
        LoadedRole,
        ErrorRole,
        PriorityRole,
        FileRole
    };
    Q_ENUM(Role)

    explicit PluginModel(PluginHost *host, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int itemCount() const;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE QString pluginIdAt(int row) const;

signals:
    void modelChanged();

private:
    void refresh();

    PluginHost *m_host = nullptr;
    QStringList m_ids;
};
