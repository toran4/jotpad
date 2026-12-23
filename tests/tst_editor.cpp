#include "notemodel.h"

#include <KLocalizedString>
#if defined(JOTPAD_HAS_KLOCALIZATION)
#include <KLocalizedQmlContext>
#else
#include <KLocalizedContext>
#endif

#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlProperty>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

class EditorFixture
{
public:
    explicit EditorFixture(const QString &configPath)
        : model(configPath)
    {
    }

    void addNotes(const QStringList &contents)
    {
        for (const QString &content : contents) {
            model.addNote();
            model.setContent(model.count() - 1, content);
        }
    }

    bool load()
    {
#if defined(JOTPAD_HAS_KLOCALIZATION)
        KLocalization::setupLocalizedContext(&engine);
#else
        engine.rootContext()->setContextObject(new KLocalizedContext(&engine));
#endif
        engine.rootContext()->setContextProperty(QStringLiteral("noteModel"), &model);
        engine.load(QUrl::fromLocalFile(QStringLiteral(JOTPAD_TEST_MAIN_QML)));
        if (engine.rootObjects().isEmpty()) {
            return false;
        }

        const QList<QObject *> children = engine.rootObjects().constFirst()->findChildren<QObject *>();
        for (QObject *child : children) {
            if (child->metaObject()->indexOfProperty("loadedIndex") >= 0
                && child->metaObject()->indexOfProperty("placeholderText") >= 0) {
                editor = child;
                break;
            }
        }
        return editor != nullptr;
    }

    QString editorText() const
    {
        return QQmlProperty::read(editor, QStringLiteral("text")).toString();
    }

    NoteModel model;
    QQmlApplicationEngine engine;
    QObject *editor = nullptr;
};

class EditorIntegrationTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void deleteActiveNote_data();
    void deleteActiveNote();
    void closeInactiveNote_data();
    void closeInactiveNote();
    void deleteOnlyNoteClearsEditor();
};

void EditorIntegrationTest::deleteActiveNote_data()
{
    QTest::addColumn<int>("deletedIndex");
    QTest::addColumn<int>("expectedIndex");
    QTest::addColumn<QStringList>("remainingContents");

    QTest::newRow("first") << 0 << 0 << QStringList{QStringLiteral("B"), QStringLiteral("C")};
    QTest::newRow("middle") << 1 << 1 << QStringList{QStringLiteral("A"), QStringLiteral("C")};
    QTest::newRow("last") << 2 << 1 << QStringList{QStringLiteral("A"), QStringLiteral("B")};
}

void EditorIntegrationTest::deleteActiveNote()
{
    QFETCH(int, deletedIndex);
    QFETCH(int, expectedIndex);
    QFETCH(QStringList, remainingContents);

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    EditorFixture fixture(tempDir.filePath(QStringLiteral("editorrc")));
    fixture.addNotes({QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")});
    QVERIFY(fixture.load());

    fixture.model.setCurrentIndex(deletedIndex);
    QCOMPARE(fixture.editorText(), QString(QChar('A' + deletedIndex)));
    fixture.model.removeNote(deletedIndex);

    QCOMPARE(fixture.model.count(), remainingContents.size());
    QCOMPARE(fixture.model.currentIndex(), expectedIndex);
    QCOMPARE(fixture.editorText(), remainingContents.at(expectedIndex));

    // Editing after deletion must update the displayed surviving note, without
    // mixing in the deleted text or changing the other note.
    QVERIFY(QQmlProperty::write(fixture.editor, QStringLiteral("text"), QStringLiteral("edited")));
    remainingContents[expectedIndex] = QStringLiteral("edited");
    for (int i = 0; i < remainingContents.size(); ++i) {
        QCOMPARE(fixture.model.getContent(i), remainingContents.at(i));
    }
}

void EditorIntegrationTest::closeInactiveNote_data()
{
    QTest::addColumn<int>("selectedIndex");
    QTest::addColumn<int>("deletedIndex");
    QTest::addColumn<int>("expectedIndex");
    QTest::addColumn<QStringList>("remainingContents");

    QTest::newRow("earlier than first") << 1 << 0 << 0 << QStringList{QStringLiteral("B"), QStringLiteral("C")};
    QTest::newRow("earlier than last") << 2 << 0 << 1 << QStringList{QStringLiteral("B"), QStringLiteral("C")};
    QTest::newRow("later than first") << 0 << 2 << 0 << QStringList{QStringLiteral("A"), QStringLiteral("B")};
    QTest::newRow("later than middle") << 1 << 2 << 1 << QStringList{QStringLiteral("A"), QStringLiteral("B")};
}

void EditorIntegrationTest::closeInactiveNote()
{
    QFETCH(int, selectedIndex);
    QFETCH(int, deletedIndex);
    QFETCH(int, expectedIndex);
    QFETCH(QStringList, remainingContents);

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    EditorFixture fixture(tempDir.filePath(QStringLiteral("editorrc")));
    fixture.addNotes({QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")});
    QVERIFY(fixture.load());

    fixture.model.setCurrentIndex(selectedIndex);
    const QString selectedContent = fixture.editorText();
    fixture.model.removeNote(deletedIndex);

    QCOMPARE(fixture.model.count(), remainingContents.size());
    QCOMPARE(fixture.model.currentIndex(), expectedIndex);
    QCOMPARE(fixture.editorText(), selectedContent);
    QCOMPARE(fixture.editorText(), remainingContents.at(expectedIndex));
    for (int i = 0; i < remainingContents.size(); ++i) {
        QCOMPARE(fixture.model.getContent(i), remainingContents.at(i));
    }
}

void EditorIntegrationTest::deleteOnlyNoteClearsEditor()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    EditorFixture fixture(tempDir.filePath(QStringLiteral("editorrc")));
    fixture.addNotes({QStringLiteral("only note")});
    QVERIFY(fixture.load());

    fixture.model.removeNote(0);
    QCOMPARE(fixture.model.count(), 0);
    QCOMPARE(fixture.model.currentIndex(), -1);
    QVERIFY(fixture.editorText().isEmpty());
}

int main(int argc, char *argv[])
{
    // Keep Qt's QML Settings and all test notes away from the user's real files.
    QTemporaryDir configHome;
    if (!configHome.isValid()) {
        return 1;
    }
    qputenv("XDG_CONFIG_HOME", configHome.path().toUtf8());

    QApplication app(argc, argv);
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("jotpad"));

    EditorIntegrationTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_editor.moc"
