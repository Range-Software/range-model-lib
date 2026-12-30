#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include "rml_file_utils.h"
#include "rml_model.h"

class TestFileUtils : public QObject
{
    Q_OBJECT

private slots:

    void timeStep_data();
    void timeStep();
    void findTimeStep();
    void modelRecord();
    void removeRecords_data();
    void removeRecords();
    void removeRecordsKeepsLink();
    void removeRecordsWithoutModelFile();
    void removeRecordsOldJsonLink();

private:

    //! Write model with three time steps and return its records.
    static QStringList writeRecords(const QString &fileName)
    {
        RModel model;
        model.setName("Beam");
        model.getTimeSolver().setEnabled(true);
        model.getTimeSolver().setTimes({0.0,1.0,2.0});
        QStringList records;
        for (uint i=0;i<3;i++)
        {
            model.getTimeSolver().setCurrentTimeStep(i);
            model.write(fileName);
            records.append(RFileUtils::getFileNameWithTimeStep(fileName,i+1));
        }
        return records;
    }

    static uint readTimeStep(const QString &fileName)
    {
        RModel model;
        model.read(fileName);
        return model.getTimeSolver().getCurrentTimeStep();
    }

    static void createFile(const QString &fileName)
    {
        QFile file(fileName);
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
};

void TestFileUtils::timeStep_data()
{
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<QString>("without");
    QTest::addColumn<QString>("with");

    QTest::newRow("empty") << "" << "" << "";
    QTest::newRow("plain") << "/a/Beam.rbm" << "/a/Beam.rbm" << "/a/Beam-00000012.rbm";
    QTest::newRow("no extension") << "Beam" << "Beam" << "Beam-00000012";
    QTest::newRow("time step") << "/a/Beam-00000345.rbm" << "/a/Beam.rbm" << "/a/Beam-00000012.rbm";
    QTest::newRow("older version") << "/a/Beam-00345.rbm" << "/a/Beam.rbm" << "/a/Beam-00000012.rbm";
    QTest::newRow("date") << "Beam-20261229.rbm" << "Beam-20261229.rbm" << "Beam-20261229-00000012.rbm";
    QTest::newRow("date, day first") << "Beam-01012026.rbm" << "Beam-01012026.rbm" << "Beam-01012026-00000012.rbm";
    QTest::newRow("other number") << "Beam-001.rbm" << "Beam-001.rbm" << "Beam-001-00000012.rbm";
    QTest::newRow("text") << "Beam-00abcdef.rbm" << "Beam-00abcdef.rbm" << "Beam-00abcdef-00000012.rbm";
}

void TestFileUtils::timeStep()
{
    QFETCH(QString, fileName);
    QFETCH(QString, without);
    QFETCH(QString, with);

    QCOMPARE(RFileUtils::getFileNameWithOutTimeStep(fileName), without);
    QCOMPARE(RFileUtils::getFileNameWithTimeStep(fileName,12), with);
}

//! Files of older versions are found, files with the current naming are preferred.
void TestFileUtils::findTimeStep()
{
    QTemporaryDir dir;
    const QString fileName = dir.filePath("Beam.rbm");
    const QString current = dir.filePath("Beam-00000003.rbm");
    const QString old = dir.filePath("Beam-00003.rbm");

    QCOMPARE(RFileUtils::findFileNameWithTimeStep(fileName,3), current);
    QVERIFY(RFileUtils::findFilesWithTimeStep(fileName,3).isEmpty());

    createFile(old);
    QCOMPARE(RFileUtils::findFileNameWithTimeStep(fileName,3), old);
    QCOMPARE(RFileUtils::findFilesWithTimeStep(fileName,3), QStringList({old}));

    createFile(current);
    QCOMPARE(RFileUtils::findFileNameWithTimeStep(fileName,3), current);
    QCOMPARE(RFileUtils::findFilesWithTimeStep(fileName,3), QStringList({current,old}));
}

void TestFileUtils::modelRecord()
{
    QTemporaryDir dir;
    RModel model;
    model.getTimeSolver().setEnabled(true);

    const QString fileName = dir.filePath("Beam.rbm");
    QCOMPARE(model.write(fileName), fileName);
    QVERIFY(QFile::exists(fileName));
    QVERIFY(QFile::exists(dir.filePath("Beam-00000001.rbm")));
}

void TestFileUtils::removeRecords_data()
{
    QTest::addColumn<QString>("extension");

    QTest::newRow("binary") << RModel::getDefaultFileExtension(true);
    QTest::newRow("ascii") << RModel::getDefaultFileExtension(false);
    QTest::newRow("json") << RModel::getJsonFileExtension();
}

//! Model can be opened without its records and holds the last one.
void TestFileUtils::removeRecords()
{
    QFETCH(QString, extension);

    QTemporaryDir dir;
    const QString fileName = dir.filePath("Beam." + extension);
    const QStringList records = writeRecords(fileName);
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(), 4);

    QCOMPARE(RModel::removeRecords(fileName,records), QStringList());
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList("Beam." + extension));
    QCOMPARE(RModel::readLinkTarget(fileName), QString());
    QCOMPARE(readTimeStep(fileName), 2u);
}

//! Link to a record which is not removed does not change.
void TestFileUtils::removeRecordsKeepsLink()
{
    QTemporaryDir dir;
    const QString fileName = dir.filePath("Beam.rbm");
    const QStringList records = writeRecords(fileName);

    // Missing file is reported.
    const QString missing = dir.filePath("Beam-00000009.rbm");
    QCOMPARE(RModel::removeRecords(fileName,{records[0],missing}), QStringList(missing));
    QVERIFY(!QFile::exists(records[0]));
    QVERIFY(QFile::exists(records[1]));
    QCOMPARE(QFileInfo(RModel::readLinkTarget(fileName)), QFileInfo(records[2]));
    QCOMPARE(readTimeStep(fileName), 2u);
}

//! Opened record becomes the model file if there is none.
void TestFileUtils::removeRecordsWithoutModelFile()
{
    QTemporaryDir dir;
    const QString fileName = dir.filePath("Beam.rbm");
    const QStringList records = writeRecords(fileName);
    QVERIFY(QFile::remove(fileName));

    QCOMPARE(RModel::removeRecords(records[1],records), QStringList());
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList("Beam.rbm"));
    QCOMPARE(readTimeStep(fileName), 1u);
}

void TestFileUtils::removeRecordsOldJsonLink()
{
    QTemporaryDir dir;
    const QString fileName = dir.filePath("Beam.json");
    const QStringList records = writeRecords(fileName);
    QFile link(fileName);
    QVERIFY(link.open(QIODevice::WriteOnly));
    link.write("{\"link\": \"Beam-00000002.json\"}");
    link.close();

    QCOMPARE(RModel::removeRecords(fileName,records), QStringList());
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList("Beam.json"));
    QCOMPARE(readTimeStep(fileName), 1u);
}

QTEST_APPLESS_MAIN(TestFileUtils)

#include "tst_file_utils.moc"
