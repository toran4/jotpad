#include "notemodel.h"

#include <KConfig>
#include <KConfigGroup>

#include <kconfig_version.h>

#include <QDebug>

NoteModel::NoteModel(const QString &configName, QObject *parent)
    : QAbstractListModel(parent)
    , m_configName(configName)
{
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(1000);
    connect(&m_saveTimer, &QTimer::timeout, this, [this]() {
        saveToConfig();
    });
}

int NoteModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_notes.size();
}

QVariant NoteModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_notes.size()) {
        return {};
    }

    const Note &note = m_notes.at(index.row());
    switch (role) {
    case TitleRole:
        return note.title;
    case ContentRole:
        return note.content;
    }
    return {};
}

bool NoteModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_notes.size()) {
        return false;
    }

    Note &note = m_notes[index.row()];
    const QString newValue = value.toString();
    switch (role) {
    case TitleRole:
        if (note.title == newValue) {
            return true;
        }
        note.title = newValue;
        break;
    case ContentRole:
        if (note.content == newValue) {
            return true;
        }
        note.content = newValue;
        break;
    default:
        return false;
    }
    Q_EMIT dataChanged(index, index, {role});
    scheduleSave();
    return true;
}

QHash<int, QByteArray> NoteModel::roleNames() const
{
    return {
        {TitleRole, "title"},
        {ContentRole, "content"},
    };
}

int NoteModel::count() const
{
    return m_notes.size();
}

int NoteModel::currentIndex() const
{
    return m_currentIndex;
}

void NoteModel::setCurrentIndex(int index)
{
    if (m_currentIndex == index) {
        return;
    }
    m_currentIndex = index;
    Q_EMIT currentIndexChanged();
    scheduleSave();
}

bool NoteModel::suppressCloseWarning() const
{
    return m_suppressCloseWarning;
}

void NoteModel::setSuppressCloseWarning(bool suppress)
{
    if (m_suppressCloseWarning == suppress) {
        return;
    }
    m_suppressCloseWarning = suppress;
    saveToConfig();
    Q_EMIT suppressCloseWarningChanged();
}

QString NoteModel::nextDefaultTitle() const
{
    int n = m_noteCounter + 1;
    // Find a title that doesn't already exist
    while (true) {
        QString candidate = QStringLiteral("Note %1").arg(n);
        bool found = false;
        for (const auto &note : m_notes) {
            if (note.title == candidate) {
                found = true;
                break;
            }
        }
        if (!found) {
            return candidate;
        }
        ++n;
    }
}

void NoteModel::addNote()
{
    ++m_noteCounter;
    Note note;
    note.title = nextDefaultTitle();
    note.content = QString();

    beginInsertRows(QModelIndex(), m_notes.size(), m_notes.size());
    m_notes.append(note);
    endInsertRows();

    setCurrentIndex(m_notes.size() - 1);
    Q_EMIT countChanged();
    scheduleSave();
}

void NoteModel::removeNote(int index)
{
    if (index < 0 || index >= m_notes.size()) {
        return;
    }

    beginRemoveRows(QModelIndex(), index, index);
    m_notes.remove(index);
    endRemoveRows();

    if (m_notes.isEmpty()) {
        setCurrentIndex(-1);
    } else if (index < m_currentIndex) {
        // Keep the same note selected after an earlier tab is removed.
        setCurrentIndex(m_currentIndex - 1);
    } else if (index == m_currentIndex) {
        setCurrentIndex(qMin(index, m_notes.size() - 1));
    }

    // This must come after the selection update. It also tells the editor to
    // reload when the selected note was replaced at the same numeric index.
    Q_EMIT countChanged();
    scheduleSave();
}

void NoteModel::setTitle(int index, const QString &title)
{
    setData(createIndex(index, 0), title, TitleRole);
}

void NoteModel::setContent(int index, const QString &content)
{
    setData(createIndex(index, 0), content, ContentRole);
}

QString NoteModel::getTitle(int index) const
{
    if (index < 0 || index >= m_notes.size()) {
        return {};
    }
    return m_notes.at(index).title;
}

QString NoteModel::getContent(int index) const
{
    if (index < 0 || index >= m_notes.size()) {
        return {};
    }
    return m_notes.at(index).content;
}

void NoteModel::loadFromConfig()
{
    KConfig config(m_configName);
    KConfigGroup general = config.group(QStringLiteral("General"));

    m_suppressCloseWarning = general.readEntry("suppressCloseWarning", false);
    int count = general.readEntry("count", 0);
    int savedCurrent = general.readEntry("currentIndex", 0);
    int maxCounter = 0;

    beginResetModel();
    m_notes.clear();

    for (int i = 0; i < count; ++i) {
        KConfigGroup noteGroup = config.group(QStringLiteral("Note_%1").arg(i));
        Note note;
        note.title = noteGroup.readEntry("title", QStringLiteral("Note %1").arg(i + 1));
        note.content = noteGroup.readEntry("content", QString());
        m_notes.append(note);

        // Track highest note number from default titles
        if (note.title.startsWith(QLatin1String("Note "))) {
            bool ok = false;
            int n = note.title.mid(5).toInt(&ok);
            if (ok && n > maxCounter) {
                maxCounter = n;
            }
        }
    }

    m_noteCounter = maxCounter;
    endResetModel();

    if (!m_notes.isEmpty()) {
        m_currentIndex = qBound(0, savedCurrent, m_notes.size() - 1);
        Q_EMIT currentIndexChanged();
    } else {
        m_currentIndex = -1;
    }
    Q_EMIT countChanged();
}

void NoteModel::scheduleSave()
{
    // Do not restart the timer on every keystroke: even continuous typing
    // should reach disk periodically.
    if (!m_saveTimer.isActive()) {
        m_saveTimer.start();
    }
}

bool NoteModel::saveToConfig()
{
    m_saveTimer.stop();

    KConfig config(m_configName);
    KConfigGroup general = config.group(QStringLiteral("General"));
    general.writeEntry("count", m_notes.size());
    general.writeEntry("currentIndex", m_currentIndex);
    general.writeEntry("suppressCloseWarning", m_suppressCloseWarning);

    // Remove old note groups first
    const QStringList groups = config.groupList();
    for (const QString &grp : groups) {
        if (grp.startsWith(QLatin1String("Note_"))) {
            config.deleteGroup(grp);
        }
    }

    for (int i = 0; i < m_notes.size(); ++i) {
        KConfigGroup noteGroup = config.group(QStringLiteral("Note_%1").arg(i));
        noteGroup.writeEntry("title", m_notes.at(i).title);
        noteGroup.writeEntry("content", m_notes.at(i).content);
    }

#if KCONFIG_VERSION_MAJOR > 6 || (KCONFIG_VERSION_MAJOR == 6 && KCONFIG_VERSION_MINOR >= 33)
    const bool saved = config.syncNow();
#else
    const bool saved = config.sync();
#endif
    if (!saved) {
        qWarning() << "Failed to save notes using configuration" << m_configName;
        return false;
    }
    return true;
}
