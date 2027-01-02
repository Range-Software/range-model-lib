#include <cmath>
#include <limits>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

#include <rbl_error.h>

#include "rml_model.h"

class TestModelJson : public QObject
{
    Q_OBJECT

private slots:

    void emptyObject();
    void roundTrip();
    void nonFiniteValues();
    void invalidValues();
    void isoDefaults();
    void defaultNames();
    void fileRoundTrip();
    void fileRecords();
    void fileSingle();
    void fileLayout();
    void fileCompressed();
    void fileCompressedDamaged();
    void fileCompressedParts();
    void fileLink();
    void fileLinkCycle();
    void fileWithoutOptionalData();
    void fileInvalidReferences();
    void fileInvalid_data();
    void fileInvalid();
};

namespace
{

    //! Create model with all kinds of entities, problem setup and results.
    RModel createModel()
    {
        RModel model;

        model.setName("Test model");
        model.setDescription("Model with \"quotes\" and\nnew line");

        model.addNode(RNode(0.0,0.0,0.0));
        model.addNode(RNode(1.0,0.0,0.0));
        model.addNode(RNode(0.0,1.0/3.0,0.0));
        model.addNode(RNode(0.0,0.0,1.0e-7));

        const auto addElement = [&model](RElementType type, uint groupID)
        {
            RElement element(type);
            for (uint i=0;i<element.size();i++)
            {
                element.setNodeId(i,i);
            }
            model.addElement(element,true,groupID);
        };
        addElement(R_ELEMENT_POINT,0);
        addElement(R_ELEMENT_TRUSS1,0);
        addElement(R_ELEMENT_TRI1,0);
        addElement(R_ELEMENT_TETRA1,0);

        model.getPoint(0).setVolume(0.1);
        model.getLine(0).setCrossArea(0.2);
        model.getSurface(0).setThickness(0.3);
        model.getSurface(0).setName("Wall");
        model.getSurface(0).getData().setVisible(false);
        model.getSurface(0).getData().setDrawBoundaryConditions(true);
        model.getVolume(0).setMaterial(RMaterial::generateDefault());

        RBoundaryCondition boundaryCondition(R_BOUNDARY_CONDITION_TEMPERATURE);
        boundaryCondition.getComponent(0).add(10.0,350.0);
        boundaryCondition.getComponent(0).add(20.0,400.0);
        model.getSurface(0).addBoundaryCondition(boundaryCondition);
        model.getVolume(0).addInitialCondition(RInitialCondition(R_INITIAL_CONDITION_TEMPERATURE));

        RVectorField vectorField;
        vectorField.setVariableType(R_VARIABLE_VELOCITY);
        vectorField.addElementGroupID(3);
        model.addVectorField(vectorField);
        model.addScalarField(RScalarField());
        RStreamLine streamLine;
        streamLine.setVariableType(R_VARIABLE_VELOCITY);
        streamLine.setPosition(RR3Vector(0.1,0.2,0.3));
        streamLine.setLineWidth(5);
        model.addStreamLine(streamLine);
        RCut cut;
        cut.setPlane(RPlane(RR3Vector(0.1,0.2,0.3),RR3Vector(0.0,1.0,0.0)));
        cut.addElementGroupID(3);
        model.addCut(cut);
        RIso iso;
        iso.setVariableType(R_VARIABLE_TEMPERATURE);
        iso.setVariableValue(300.5);
        iso.addElementGroupID(3);
        model.addIso(iso);

        model.setProblemTaskTree(RProblemTaskItem::generateDefaultTree(R_PROBLEM_HEAT | R_PROBLEM_STRESS));
        model.getTimeSolver().setEnabled(true);
        model.getMatrixSolverConf(RMatrixSolverConf::GMRES).setNInnerIterations(123);
        model.getMonitoringPointManager().push_back(RMonitoringPoint(R_VARIABLE_TEMPERATURE,RR3Vector(1.0,2.0,3.0)));
        model.getProblemSetup().setRestart(true);
        model.getProblemSetup().getModalSetup().setMethod(R_MODAL_MULTIPLE_MODES);
        model.getProblemSetup().getFluidSetup().setTurbulenceModel(R_TURBULENCE_MODEL_K_EPSILON);
        model.getProblemSetup().getFluidSetup().setTurbulenceIntensity(0.08);
        model.getProblemSetup().getFluidSetup().setInterfaceTracking(true);

        RVariable variable(R_VARIABLE_TEMPERATURE,R_VARIABLE_APPLY_NODE);
        variable.resize(1,model.getNNodes());
        for (uint i=0;i<model.getNNodes();i++)
        {
            variable.setValue(0,i,300.0 + i/7.0);
        }
        model.addVariable(variable);
        model.setSupportReactions({RSupportReaction(R_ENTITY_GROUP_SURFACE,"Wall",RR3Vector(1.0,2.0,3.0))},
                                  RR3Vector(-1.0,-2.0,-3.0));

        model.setSurfaceNeighbors(std::vector<RUVector>(model.getNElements()));
        std::vector<RUVector> volumeNeighbors(model.getNElements());
        volumeNeighbors[3].push_back(3);
        model.setVolumeNeighbors(volumeNeighbors);

        return model;
    }

    static QByteArray readFile(const QString &fileName)
    {
        QFile file(fileName);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

    static void writeFile(const QString &fileName, const QByteArray &data)
    {
        QFile file(fileName);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(data);
    }

    static void createLink(const QString &fileName, const QString &target)
    {
        QFile file(fileName);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(QJsonObject({{"link",target}})).toJson());
    }

    //! Return content of the binary file the model is written to.
    QByteArray toBinary(const RModel &model)
    {
        QTemporaryDir dir;
        const QString fileName = dir.filePath("model." + RModel::getDefaultFileExtension(true));
        QFile file(model.write(fileName,false));
        if (!file.open(QIODevice::ReadOnly))
        {
            return QByteArray();
        }
        return file.readAll();
    }

}

void TestModelJson::emptyObject()
{
    const RModel model = RModel::fromJson(QJsonObject());

    QCOMPARE(model.getNNodes(), 0u);
    QCOMPARE(model.getNElements(), 0u);
    QCOMPARE(model.toJson(), RModel().toJson());
}

void TestModelJson::roundTrip()
{
    const RModel model = createModel();

    // Go through the text, so that precision of written numbers is tested too.
    const QByteArray text = QJsonDocument(model.toJson()).toJson();
    const RModel readModel = RModel::fromJson(QJsonDocument::fromJson(text).object());

    QCOMPARE(readModel.getName(), model.getName());
    QCOMPARE(readModel.getNNodes(), 4u);
    QCOMPARE(readModel.getNElements(), 4u);
    QCOMPARE(readModel.getNPoints(), 1u);
    QCOMPARE(readModel.getNLines(), 1u);
    QCOMPARE(readModel.getNSurfaces(), 1u);
    QCOMPARE(readModel.getNVolumes(), 1u);
    QCOMPARE(readModel.getSurface(0).getThickness(), 0.3);
    QCOMPARE(readModel.getNVariables(), 1u);
    QCOMPARE(readModel.toJson(), model.toJson());

    // Binary file holds everything that is saved with the model.
    const QByteArray binary = toBinary(model);
    QVERIFY(!binary.isEmpty());
    QVERIFY(toBinary(readModel) == binary);
}

void TestModelJson::nonFiniteValues()
{
    RModel model = createModel();
    model.getVariable(0).setValue(0,0,std::numeric_limits<double>::quiet_NaN());
    model.getVariable(0).setValue(0,1,-std::numeric_limits<double>::infinity());

    const QByteArray text = QJsonDocument(model.toJson()).toJson();
    const RModel readModel = RModel::fromJson(QJsonDocument::fromJson(text).object());

    QCOMPARE(readModel.getVariable(0).getNValues(), 4u);
    QVERIFY(std::isnan(readModel.getVariable(0).getValue(0,0)));
    QCOMPARE(readModel.getVariable(0).getValue(0,1), -std::numeric_limits<double>::infinity());
}

void TestModelJson::invalidValues()
{
    QJsonObject jSurface;
    jSurface["thickness"] = "thick";
    jSurface["elementIDs"] = QJsonArray({-1});

    QJsonObject json;
    json["name"] = 5;
    json["surfaces"] = QJsonArray({jSurface});

    const RModel model = RModel::fromJson(json);

    // Values of a wrong type are ignored and defaults are kept.
    QCOMPARE(model.getName(), RModel().getName());
    QCOMPARE(model.getNSurfaces(), 1u);
    QCOMPARE(model.getSurface(0).getThickness(), RSurface().getThickness());
    QCOMPARE(model.getSurface(0).size(), 0u);
}

//! Iso constructed without a variable is written and read as such.
void TestModelJson::isoDefaults()
{
    QCOMPARE(RIso().getVariableType(), R_VARIABLE_NONE);
    QCOMPARE(RIso().getVariableValue(), 0.0);

    const RIso iso = RIso::fromJson(QJsonObject());
    QCOMPARE(iso.getVariableType(), R_VARIABLE_NONE);
    QCOMPARE(iso.getVariableValue(), 0.0);
    QCOMPARE(iso.toJson()["variableType"].toString(), QString("var-none"));
}

//! Entities without a name get the default one of their class.
void TestModelJson::defaultNames()
{
    const QJsonObject json;
    QCOMPARE(RPoint::fromJson(json).getName(), RPoint::defaultName);
    QCOMPARE(RLine::fromJson(json).getName(), RLine::defaultName);
    QCOMPARE(RSurface::fromJson(json).getName(), RSurface::defaultName);
    QCOMPARE(RVolume::fromJson(json).getName(), RVolume::defaultName);
    QCOMPARE(RVectorField::fromJson(json).getName(), RVectorField::defaultName);
    QCOMPARE(RScalarField::fromJson(json).getName(), RScalarField::defaultName);
    QCOMPARE(RStreamLine::fromJson(json).getName(), RStreamLine::defaultName);
    QCOMPARE(RCut::fromJson(json).getName(), RCut::defaultName);
    QCOMPARE(RIso::fromJson(json).getName(), RIso::defaultName);

    // Empty name is a name too.
    QCOMPARE(RCut::fromJson(QJsonObject({{"name",""}})).getName(), QString());
}

void TestModelJson::fileRoundTrip()
{
    QTemporaryDir dir;
    const QString fileName = dir.filePath("model." + RModel::getJsonFileExtension());
    const RModel model = createModel();

    QCOMPARE(model.write(fileName), fileName);

    RModel readModel;
    readModel.read(fileName);
    QCOMPARE(readModel.toJson(), model.toJson());
}

//! Each time step has its own file, model file is a whole model with the last written one.
void TestModelJson::fileRecords()
{
    QTemporaryDir dir;
    const QString fileName = dir.filePath("model.json");
    RModel model = createModel();
    model.getTimeSolver().setEnabled(true);
    model.getTimeSolver().setTimes({0.0,1.0});

    model.getTimeSolver().setCurrentTimeStep(0);
    QCOMPARE(model.write(fileName), fileName);
    const QJsonObject first = model.toJson();
    model.getTimeSolver().setCurrentTimeStep(1);
    QCOMPARE(model.write(fileName), fileName);
    const QJsonObject second = model.toJson();
    QVERIFY(first != second);

    QCOMPARE(QDir(dir.path()).entryList(QDir::Files,QDir::Name),
             QStringList({"model-00000001.json","model-00000002.json","model.json"}));

    QFile modelFile(fileName);
    QVERIFY(modelFile.open(QIODevice::ReadOnly));
    const QByteArray text = modelFile.readAll();
    QCOMPARE(QJsonDocument::fromJson(text).object(), second);
    QVERIFY2(!text.contains('\n'), "File is not compact.");

    RModel readModel;
    readModel.read(fileName);
    QCOMPARE(readModel.toJson(), second);
    readModel.read(dir.filePath("model-00000001.json"));
    QCOMPARE(readModel.toJson(), first);
}

//! Without record file, and without records, whole model is in a single file.
void TestModelJson::fileSingle()
{
    RModel model = createModel();

    QTemporaryDir noLinkDir;
    model.getTimeSolver().setEnabled(true);
    model.write(noLinkDir.filePath("model.json"),false);
    QCOMPARE(QDir(noLinkDir.path()).entryList(QDir::Files), QStringList("model.json"));

    QTemporaryDir steadyDir;
    model.getTimeSolver().setEnabled(false);
    model.write(steadyDir.filePath("model.json"),true);
    QCOMPARE(QDir(steadyDir.path()).entryList(QDir::Files), QStringList("model.json"));

    RModel readModel;
    readModel.read(steadyDir.filePath("model.json"));
    QCOMPARE(readModel.toJson(), model.toJson());
}

//! Files are compact by default, layout of the read file is kept when the model is written.
void TestModelJson::fileLayout()
{
    const auto isCompact = [](const QString &fileName)
    {
        QFile file(fileName);
        return file.open(QIODevice::ReadOnly) && !file.readAll().contains('\n');
    };

    QTemporaryDir dir;
    RModel model = createModel();
    model.getTimeSolver().setEnabled(false);
    QVERIFY(model.getJsonCompact());

    model.write(dir.filePath("compact.json"));
    QVERIFY(isCompact(dir.filePath("compact.json")));
    model.setJsonCompact(false);
    model.write(dir.filePath("expanded.json"));
    QVERIFY(!isCompact(dir.filePath("expanded.json")));

    // Layout is not part of the model.
    RModel readModel;
    readModel.read(dir.filePath("expanded.json"));
    QVERIFY(!readModel.getJsonCompact());
    QCOMPARE(readModel.toJson(), model.toJson());
    readModel.write(dir.filePath("copy.json"));
    QVERIFY(!isCompact(dir.filePath("copy.json")));

    readModel.read(dir.filePath("compact.json"));
    QVERIFY(readModel.getJsonCompact());
    QCOMPARE(readModel.toJson(), model.toJson());

    QVERIFY(!RModel(model).getJsonCompact());
}

//! Compressed file is a standard gzip file with a compact model.
void TestModelJson::fileCompressed()
{
    QTemporaryDir dir;
    const QString fileName = dir.filePath("model.json.gz");
    RModel model = createModel();
    model.getTimeSolver().setEnabled(false);
    model.setJsonCompact(false);
    QCOMPARE(model.write(fileName), fileName);

    const QByteArray data = readFile(fileName);
    QVERIFY(data.startsWith("\x1f\x8b\x08"));

    // Trailer holds the size of the uncompressed file, Beam.json with the compact layout.
    model.setJsonCompact(true);
    model.write(dir.filePath("plain.json"));
    const QByteArray plain = readFile(dir.filePath("plain.json"));
    QCOMPARE(qFromLittleEndian<quint32>(data.constData() + data.size() - 4), quint32(plain.size()));
    QVERIFY(data.size() < plain.size());

    RModel readModel;
    readModel.read(fileName);
    QCOMPARE(readModel.toJson(), model.toJson());

    // Content is recognized also with the other extension.
    QVERIFY(QFile::copy(fileName,dir.filePath("renamed.json")));
    QVERIFY(QFile::copy(dir.filePath("plain.json"),dir.filePath("renamed.json.gz")));
    for (const QString &name : {"renamed.json","renamed.json.gz"})
    {
        RModel renamedModel;
        renamedModel.read(dir.filePath(name));
        QCOMPARE(renamedModel.toJson(), model.toJson());
    }
}

//! Damaged or incomplete file is refused and the model does not change.
void TestModelJson::fileCompressedDamaged()
{
    QTemporaryDir dir;
    const QString fileName = dir.filePath("model.json.gz");
    RModel model = createModel();
    model.getTimeSolver().setEnabled(false);
    model.write(fileName);
    const QByteArray data = readFile(fileName);

    QByteArray changed(data);
    changed[data.size()/2] = char(changed[data.size()/2] ^ 0xff);
    QByteArray checksum(data);
    checksum[data.size()-6] = char(checksum[data.size()-6] ^ 0xff);

    for (const QByteArray &damaged : {data.left(data.size()/2),data.chopped(1),data.left(2),changed,checksum})
    {
        writeFile(fileName,damaged);
        RModel readModel;
        readModel.setName("Kept");
        QVERIFY_THROWS_EXCEPTION(RError, readModel.read(fileName));
        QCOMPARE(readModel.getName(), QString("Kept"));
    }
}

//! Gzip file can consist of more parts, each compressed on its own.
void TestModelJson::fileCompressedParts()
{
    QTemporaryDir dir;
    const QString fileName = dir.filePath("model.json.gz");

    // {"nodes": [], "elements": []} compressed by gzip in two parts.
    writeFile(fileName,QByteArray::fromHex("1f8b08000000000000ffab56cacb4f492d56b252888ed551504acd0100169c76bf11000000") + QByteArray::fromHex("1f8b08000000000000ff4bcd4dcd2b2956b252888ead05007b821e460c000000"));
    RModel readModel;
    readModel.read(fileName);
    QCOMPARE(readModel.getNNodes(), 0u);
}

//! Link files are not written any more, but can be read.
void TestModelJson::fileLink()
{
    QTemporaryDir dir;
    RModel model = createModel();
    model.getTimeSolver().setEnabled(false);
    model.write(dir.filePath("target.json"));
    createLink(dir.filePath("model.json"),"target.json");

    RModel readModel;
    readModel.read(dir.filePath("model.json"));
    QCOMPARE(readModel.toJson(), model.toJson());
}

void TestModelJson::fileLinkCycle()
{
    QTemporaryDir dir;
    const QString fileName = dir.filePath("model.json");
    createLink(fileName,"model.json");

    RModel model;
    QVERIFY_THROWS_EXCEPTION(RError, model.read(fileName));
}

//! Neighbors and sizes of results are found if they are left out.
void TestModelJson::fileWithoutOptionalData()
{
    QTemporaryDir dir;

    // Two triangles sharing an edge.
    QJsonObject json = QJsonDocument::fromJson(R"({
        "nodes": [ {"x":0,"y":0,"z":0}, {"x":1,"y":0,"z":0}, {"x":1,"y":1,"z":0}, {"x":0,"y":1,"z":0} ],
        "elements": [ {"type":"elem-triangle1","nodeIDs":[0,1,2]}, {"type":"elem-triangle1","nodeIDs":[0,2,3]} ],
        "surfaces": [ {"elementIDs":[0,1]} ]
    })").object();
    QFile file(dir.filePath("model.json"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(json).toJson());
    file.close();

    RModel model;
    model.read(file.fileName());

    QVERIFY(model.getNeighborIDs(0));
    QCOMPARE(*model.getNeighborIDs(0), RUVector(1,1));
    QCOMPARE(*model.getNeighborIDs(1), RUVector(1,0));
    QCOMPARE(model.RResults::getNNodes(), 4u);
    QCOMPARE(model.RResults::getNElements(), 2u);
}

//! References of post-processing entities and results which do not fit the mesh are removed.
void TestModelJson::fileInvalidReferences()
{
    QTemporaryDir dir;
    RModel model = createModel();
    model.getCut(0).addElementGroupID(100);
    model.getVariable(0).resize(1,model.getNNodes()-1);
    std::vector<RUVector> surfaceNeighbors(model.getNElements());
    surfaceNeighbors[2].push_back(100);
    model.setSurfaceNeighbors(surfaceNeighbors);

    const QString fileName = dir.filePath("model.json");
    model.write(fileName);

    RModel readModel;
    readModel.read(fileName);
    QCOMPARE(readModel.getCut(0).getElementGroupIDs(), std::vector<uint>({3}));
    QCOMPARE(readModel.getNVariables(), 0u);
    QVERIFY(readModel.getNeighborIDs(2)->empty());
}

void TestModelJson::fileInvalid_data()
{
    QTest::addColumn<QByteArray>("text");

    const QByteArray nodes(R"("nodes": [ {"x":0,"y":0,"z":0}, {"x":1,"y":0,"z":0} ])");

    QTest::newRow("empty file") << QByteArray();
    QTest::newRow("not json") << QByteArray("{ \"nodes\": [");
    QTest::newRow("not a model") << QByteArray("{ \"name\": \"Steel\" }");
    QTest::newRow("unknown element type") << QByteArray("{" + nodes + R"(, "elements": [ {"type":"elem-quadrilateral1","nodeIDs":[0,1,0,1]} ] })");
    QTest::newRow("wrong number of nodes") << QByteArray("{" + nodes + R"(, "elements": [ {"type":"elem-truss1","nodeIDs":[0]} ] })");
    QTest::newRow("node out of range") << QByteArray("{" + nodes + R"(, "elements": [ {"type":"elem-truss1","nodeIDs":[0,2]} ] })");
    QTest::newRow("element out of range") << QByteArray("{" + nodes + R"(, "elements": [ {"type":"elem-truss1","nodeIDs":[0,1]} ], "lines": [ {"elementIDs":[1]} ] })");
}

void TestModelJson::fileInvalid()
{
    QFETCH(QByteArray, text);

    QTemporaryDir dir;
    QFile file(dir.filePath("model.json"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
    file.close();

    RModel model = createModel();
    const QJsonObject original = model.toJson();
    QVERIFY_THROWS_EXCEPTION(RError, model.read(file.fileName()));

    // Failed read leaves the model as it was.
    QCOMPARE(model.toJson(), original);
}

QTEST_APPLESS_MAIN(TestModelJson)

#include "tst_model_json.moc"
