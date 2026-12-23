#include "notemodel.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>

#include <limits>

class NoteModelTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void defaultTitlesFillGaps();
    void invalidNoteCountIsBounded_data();
    void invalidNoteCountIsBounded();
    void saveLoadRoundTrip();
    void autosaveWritesChanges();
    void saveFailureIsReported();
};

void NoteModelTest::defaultTitlesFillGaps()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    const QString configPath = tempDir.filePath(QStringLiteral("titlesrc"));

    NoteModel model(configPath);
    model.addNote();
    QCOMPARE(model.getTitle(0), QStringLiteral("Note 1"));
    model.addNote();
    QCOMPARE(model.getTitle(1), QStringLiteral("Note 2"));

    model.removeNote(0);
    model.addNote();
    QCOMPARE(model.getTitle(1), QStringLiteral("Note 1"));

    QVERIFY(model.saveToConfig());
    NoteModel loaded(configPath);
    loaded.loadFromConfig();
    loaded.addNote();
    QCOMPARE(loaded.getTitle(2), QStringLiteral("Note 3"));
}

void NoteModelTest::invalidNoteCountIsBounded_data()
{
    QTest::addColumn<int>("savedCount");
    QTest::addColumn<int>("expectedCount");

    QTest::newRow("negative") << -10 << 0;
    QTest::newRow("maximum integer") << std::numeric_limits<int>::max() << 1000;
}

void NoteModelTest::invalidNoteCountIsBounded()
{
    QFETCH(int, savedCount);
    QFETCH(int, expectedCount);

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    const QString configPath = tempDir.filePath(QStringLiteral("invalid-countrc"));

    QFile file(configPath);
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray contents = QByteArrayLiteral("[General]\ncount=") + QByteArray::number(savedCount) + QByteArrayLiteral("\n");
    QCOMPARE(file.write(contents), contents.size());
    file.close();

    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral(".*Invalid saved note count.*")));
    NoteModel model(configPath);
    model.loadFromConfig();
    QCOMPARE(model.count(), expectedCount);
}

void NoteModelTest::saveLoadRoundTrip()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    const QString configPath = tempDir.filePath(QStringLiteral("roundtriprc"));

    NoteModel model(configPath);
    model.addNote();
    model.setTitle(0, QStringLiteral("First"));
    model.setContent(0, QString::fromUtf8("first line\nsecond line\t= ✓"));
    model.addNote();
    model.setTitle(1, QStringLiteral("Second"));
    model.setContent(1, QString::fromUtf8("Räksmörgås\n第二行"));
    model.setCurrentIndex(0);
    model.setSuppressCloseWarning(true);
    QVERIFY(model.saveToConfig());

    NoteModel loaded(configPath);
    loaded.loadFromConfig();
    QCOMPARE(loaded.count(), 2);
    QCOMPARE(loaded.currentIndex(), 0);
    QVERIFY(loaded.suppressCloseWarning());
    QCOMPARE(loaded.getTitle(0), QStringLiteral("First"));
    QCOMPARE(loaded.getContent(0), QString::fromUtf8("first line\nsecond line\t= ✓"));
    QCOMPARE(loaded.getTitle(1), QStringLiteral("Second"));
    QCOMPARE(loaded.getContent(1), QString::fromUtf8("Räksmörgås\n第二行"));
}

void NoteModelTest::autosaveWritesChanges()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    const QString configPath = tempDir.filePath(QStringLiteral("autosaverc"));

    NoteModel model(configPath);
    model.addNote();
    model.setTitle(0, QStringLiteral("Autosaved title"));
    model.setContent(0, QStringLiteral("Saved without an explicit save call"));

    // No saveToConfig() call: the model's timer must flush the edit.
    QTRY_VERIFY_WITH_TIMEOUT(
        [&configPath]() {
            NoteModel loaded(configPath);
            loaded.loadFromConfig();
            return loaded.count() == 1 && loaded.getTitle(0) == QStringLiteral("Autosaved title")
                && loaded.getContent(0) == QStringLiteral("Saved without an explicit save call");
        }(),
        5000);
}

void NoteModelTest::saveFailureIsReported()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    // A directory cannot be opened as KConfig's INI file, even as root.
    const QString configPath = tempDir.filePath(QStringLiteral("config-is-a-directory"));
    QVERIFY(QDir().mkdir(configPath));

    NoteModel model(configPath);
    model.addNote();
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral(".*Failed to save notes using configuration.*")));
    QVERIFY(!model.saveToConfig());
}

QTEST_GUILESS_MAIN(NoteModelTest)

#include "tst_notemodel.moc"
