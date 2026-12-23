#pragma once

#include <QAbstractListModel>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVector>

struct Note {
    QString title;
    QString content;
};

class NoteModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(bool suppressCloseWarning READ suppressCloseWarning WRITE setSuppressCloseWarning NOTIFY suppressCloseWarningChanged)

public:
    enum Roles {
        TitleRole = Qt::UserRole + 1,
        ContentRole,
    };

    explicit NoteModel(const QString &configName = QStringLiteral("jotpadrc"), QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const;
    int currentIndex() const;
    void setCurrentIndex(int index);
    bool suppressCloseWarning() const;
    void setSuppressCloseWarning(bool suppress);

    Q_INVOKABLE void addNote();
    Q_INVOKABLE void removeNote(int index);
    Q_INVOKABLE void setTitle(int index, const QString &title);
    Q_INVOKABLE void setContent(int index, const QString &content);
    Q_INVOKABLE QString getTitle(int index) const;
    Q_INVOKABLE QString getContent(int index) const;

    void loadFromConfig();
    bool saveToConfig();

Q_SIGNALS:
    void countChanged();
    void currentIndexChanged();
    void suppressCloseWarningChanged();

private:
    QString nextDefaultTitle() const;
    void scheduleSave();

    QString m_configName;
    QTimer m_saveTimer;
    bool m_suppressCloseWarning = false;
    QVector<Note> m_notes;
    int m_currentIndex = -1;
    int m_noteCounter = 0;
};
