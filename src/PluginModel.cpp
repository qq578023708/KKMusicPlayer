#include "PluginModel.h"

#include "PluginHost.h"

PluginModel::PluginModel(PluginHost *host, QObject *parent)
    : QAbstractListModel(parent),
      m_host(host)
{
    refresh();
    if (m_host)
        connect(m_host, &PluginHost::pluginsChanged, this, &PluginModel::refresh);
}

void PluginModel::refresh()
{
    beginResetModel();
    m_ids = m_host ? m_host->pluginIds() : QStringList();
    endResetModel();
    emit modelChanged();
}

int PluginModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_ids.size();
}

int PluginModel::itemCount() const
{
    return m_ids.size();
}

QVariant PluginModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_ids.size())
        return QVariant();
    if (!m_host)
        return QVariant();

    const QString id = m_ids.at(index.row());
    switch (role) {
    case IdRole:           return id;
    case NameRole:         return m_host->pluginName(id);
    case CapabilitiesRole: return m_host->capabilities(id).join(QStringLiteral(" · "));
    case EnabledRole:      return m_host->pluginEnabled(id);
    case LoadedRole:       return m_host->pluginLoaded(id);
    case ErrorRole:        return m_host->pluginError(id);
    case PriorityRole:     return m_host->pluginPriority(id);
    case FileRole:         return m_host->pluginFile(id);
    default:               return QVariant();
    }
}

QHash<int, QByteArray> PluginModel::roleNames() const
{
    return {
        { IdRole,           "pluginId" },
        { NameRole,         "pluginName" },
        { CapabilitiesRole, "capabilities" },
        { EnabledRole,      "enabled" },
        { LoadedRole,       "loaded" },
        { ErrorRole,        "errorMessage" },
        { PriorityRole,     "priority" },
        { FileRole,         "file" }
    };
}

QString PluginModel::pluginIdAt(int row) const
{
    if (row < 0 || row >= m_ids.size())
        return QString();
    return m_ids.at(row);
}
