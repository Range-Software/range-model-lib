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

    void extension_data();
    void extension();
    void timeStep_data();
    void timeStep();
    void findTimeStep();
    void modelRecord_data();
    void modelRecord();
    void modelWithoutRecords_data();
    void modelWithoutRecords();
    void modelFileOnly_data();
    void modelFileOnly();
    void writeRecord();
    void replaceLink_data();
    void replaceLink();
    void removeRecords_data();
    void removeRecords();
    void removeRecordsKeepsLink();
    void removeRecordsWithoutModelFile();
    void removeRecordsOldLink_data();
    void removeRecordsOldLink();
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

    static void addFormats();

    static QByteArray readFile(const QString &fileName)
    {
        QFile file(fileName);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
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

void TestFileUtils::extension_data()
{
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<QString>("extension");

    QTest::newRow("empty") << "" << "";
    QTest::newRow("plain") << "/a.b/Beam.rbm" << "rbm";
    QTest::newRow("none") << "/a.b/Beam" << "";
    QTest::newRow("dots in name") << "/a/Beam.v2.json" << "json";
    QTest::newRow("compressed json") << "/a/Beam.json.gz" << "json.gz";
    QTest::newRow("compressed json, dots in name") << "/a/Beam.v2.json.gz" << "json.gz";
    QTest::newRow("other compressed") << "/a/Beam.txt.gz" << "gz";
}

void TestFileUtils::extension()
{
    QFETCH(QString, fileName);
    QFETCH(QString, extension);

    QCOMPARE(RFileUtils::getExtension(fileName), extension);
}

void TestFileUtils::timeStep_data()
{
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<QString>("without");
    QTest::addColumn<QString>("with");

    QTest::newRow("empty") << "" << "" << "";
    QTest::newRow("plain") << "/a/Beam.rbm" << "/a/Beam.rbm" << "/a/Beam-00000012.rbm";
    QTest::newRow("double extension") << "/a/Beam.json.gz" << "/a/Beam.json.gz" << "/a/Beam-00000012.json.gz";
    QTest::newRow("double extension, time step") << "/a/Beam-00000345.json.gz" << "/a/Beam.json.gz" << "/a/Beam-00000012.json.gz";
    QTest::newRow("dots in name") << "/a.b/Beam.v2.rbm" << "/a.b/Beam.v2.rbm" << "/a.b/Beam.v2-00000012.rbm";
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

void TestFileUtils::addFormats()
{
    QTest::addColumn<QString>("extension");

    QTest::newRow("binary") << RModel::getDefaultFileExtension(true);
    QTest::newRow("ascii") << RModel::getDefaultFileExtension(false);
    QTest::newRow("json") << RModel::getJsonFileExtension(false);
    QTest::newRow("compressed json") << RModel::getJsonFileExtension(true);
}

void TestFileUtils::modelRecord_data()
{
    addFormats();
}

//! Model file is a copy of the last written record and not a link to it.
void TestFileUtils::modelRecord()
{
    QFETCH(QString, extension);

    QTemporaryDir dir;
    const QString fileName = dir.filePath("Beam." + extension);
    const QStringList records = writeRecords(fileName);

    // No temporary files are left.
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden).size(), 4);
    QCOMPARE(RModel::readLinkTarget(fileName), QString());
    QCOMPARE(readFile(fileName), readFile(records[2]));
    QVERIFY(readFile(fileName) != readFile(records[1]));

    for (const QString &record : records)
    {
        QVERIFY(QFile::remove(record));
    }
    QCOMPARE(readTimeStep(fileName), 2u);
}

void TestFileUtils::modelWithoutRecords_data()
{
    addFormats();
}

void TestFileUtils::modelWithoutRecords()
{
    QFETCH(QString, extension);

    QTemporaryDir dir;
    const QString fileName = dir.filePath("Beam." + extension);
    RModel model;
    model.setName("Beam");
    QCOMPARE(model.write(fileName), fileName);
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden), QStringList("Beam." + extension));

    RModel readModel;
    readModel.read(fileName);
    QCOMPARE(readModel.getName(), QString("Beam"));
}

void TestFileUtils::modelFileOnly_data()
{
    addFormats();
}

void TestFileUtils::modelFileOnly()
{
    QFETCH(QString, extension);

    QTemporaryDir dir;
    RModel model;
    model.getTimeSolver().setEnabled(true);
    QCOMPARE(model.write(dir.filePath("Beam-00000003." + extension),false), dir.filePath("Beam." + extension));
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden), QStringList("Beam." + extension));
}

//! Model file does not change when a record is written alone.
void TestFileUtils::writeRecord()
{
    QTemporaryDir dir;
    const QString fileName = dir.filePath("Beam.rbm");
    const QStringList records = writeRecords(fileName);
    const QByteArray before = readFile(fileName);

    RModel model;
    model.read(records[0]);
    model.setName("Changed");
    model.writeRecord(records[0]);

    QCOMPARE(readFile(fileName), before);
    model.read(records[0]);
    QCOMPARE(model.getName(), QString("Changed"));
}

void TestFileUtils::replaceLink_data()
{
    QTest::addColumn<bool>("binary");
    QTest::newRow("binary") << true;
    QTest::newRow("ascii") << false;
}

//! Link of an older version can be opened, and it is replaced by a whole model when the model is written.
void TestFileUtils::replaceLink()
{
    QFETCH(bool, binary);

    QTemporaryDir dir;
    const QString extension = RModel::getDefaultFileExtension(binary);
    const QString fileName = dir.filePath("Beam." + extension);
    const QString target = dir.filePath("Beam-00000." + extension);
    RModel model;
    model.setName("Old");
    model.writeRecord(target);
    RFileUtils::writeLink(fileName,target,RModel::version,binary);
    const QByteArray before = readFile(target);

    RModel readModel;
    readModel.read(fileName);
    QCOMPARE(readModel.getName(), QString("Old"));

    readModel.setName("New");
    readModel.write(fileName);
    QCOMPARE(RModel::readLinkTarget(fileName), QString());
    QCOMPARE(readFile(target), before);
    model.read(fileName);
    QCOMPARE(model.getName(), QString("New"));
}

void TestFileUtils::removeRecords_data()
{
    addFormats();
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
    RFileUtils::writeLink(fileName,records[2],RModel::version,true);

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

void TestFileUtils::removeRecordsOldLink_data()
{
    QTest::addColumn<bool>("binary");
    QTest::newRow("binary") << true;
    QTest::newRow("ascii") << false;
}

//! Record to which the link of an older version points becomes the model file.
void TestFileUtils::removeRecordsOldLink()
{
    QFETCH(bool, binary);

    QTemporaryDir dir;
    const QString name = "Beam." + RModel::getDefaultFileExtension(binary);
    const QString fileName = dir.filePath(name);
    const QStringList records = writeRecords(fileName);
    RFileUtils::writeLink(fileName,records[1],RModel::version,binary);

    QCOMPARE(RModel::removeRecords(fileName,records), QStringList());
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList(name));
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
