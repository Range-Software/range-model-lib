#include <QTest>
#include <QTemporaryDir>

#include <cmath>
#include <functional>
#include <limits>

#include <rbl_error.h>

#include "rml_file.h"
#include "rml_file_io.h"
#include "rml_model.h"
#include "rml_save_file.h"

//! Models saved in the ASCII format have to be read back unchanged.
class TestModelAscii : public QObject
{
    Q_OBJECT

private slots:

    void roundTrip_data();
    void roundTrip();
    void exactNumbers_data();
    void exactNumbers();
    void nonFiniteNumbers();
    void doubleQuotes();

private:

    //! Create model with one triangle.
    static RModel createModel();

    //! Add nodal results.
    static void addVariable(RModel &model, RVariableType type, const QString &name, const QString &units);

    //! Write the model and read it back.
    static RModel writeAndRead(const RModel &model);

};

typedef std::function<void(RModel&)> ModelChange;
Q_DECLARE_METATYPE(ModelChange)

RModel TestModelAscii::createModel()
{
    RModel model;
    model.setName("ASCII model");
    model.setDescription("Two words\nand a second line");
    model.setNNodes(3);
    model.getNode(0).set(0.0,0.0,0.0);
    model.getNode(1).set(1.0/3.0,0.0,0.0);
    model.getNode(2).set(0.0,1234567.891,1.0e-7/3.0);
    RElement triangle(R_ELEMENT_TRI1);
    triangle.setNodeId(0,0);
    triangle.setNodeId(1,1);
    triangle.setNodeId(2,2);
    model.addElement(triangle,true,0);
    model.getSurface(0).setName("Top face");
    model.setSurfaceNeighbors(std::vector<RUVector>(model.getNElements()));
    model.setVolumeNeighbors(std::vector<RUVector>(model.getNElements()));
    return model;
}

void TestModelAscii::addVariable(RModel &model, RVariableType type, const QString &name, const QString &units)
{
    RVariable variable(type);
    variable.setApplyType(R_VARIABLE_APPLY_NODE);
    variable.setName(name);
    variable.setUnits(units);
    variable.resize(1,model.getNNodes());
    for (uint i=0;i<model.getNNodes();i++)
    {
        variable.setValue(0,i,(i+1)/7.0);
    }
    model.addVariable(variable);
}

RModel TestModelAscii::writeAndRead(const RModel &model)
{
    QTemporaryDir dir;
    QString fileName = dir.filePath("model." + RModel::getDefaultFileExtension(false));
    model.write(fileName,false);
    RModel readModel;
    readModel.read(fileName);
    return readModel;
}

void TestModelAscii::roundTrip_data()
{
    QTest::addColumn<ModelChange>("change");

    QTest::newRow("mesh") << ModelChange([](RModel &) {});
    QTest::newRow("result name with a space") << ModelChange([](RModel &model)
    {
        addVariable(model,R_VARIABLE_ELECTRIC_POTENTIAL,"Electric potential","V");
        addVariable(model,R_VARIABLE_TEMPERATURE,"Temperature","");
    });
    QTest::newRow("result units with a space") << ModelChange([](RModel &model)
    {
        addVariable(model,R_VARIABLE_TEMPERATURE,"Temperature","deg C");
    });
    QTest::newRow("value range name with a space") << ModelChange([](RModel &model)
    {
        addVariable(model,R_VARIABLE_TEMPERATURE,"Temperature","K");
        model.getVariable(0).getVariableData().setValueRangeName("Range Heat");
    });
    QTest::newRow("cuts") << ModelChange([](RModel &model)
    {
        RCut cut;
        model.addCut(cut);
        cut.setName("Cut plane");
        cut.getElementGroupIDs() = {0};
        model.addCut(cut);
        model.addCut(cut);
    });
    QTest::newRow("isos") << ModelChange([](RModel &model)
    {
        RIso iso;
        model.addIso(iso);
        iso.setName("Iso surface");
        iso.setVariableType(R_VARIABLE_TEMPERATURE);
        iso.setVariableValue(1.0/3.0);
        iso.getElementGroupIDs() = {0};
        model.addIso(iso);
        model.addIso(iso);
    });
    QTest::newRow("turbulence model") << ModelChange([](RModel &model)
    {
        model.getProblemSetup().getFluidSetup().setTurbulenceModel(R_TURBULENCE_MODEL_K_EPSILON);
        model.getProblemSetup().getFluidSetup().setTurbulenceIntensity(0.08);
        model.getProblemSetup().getFluidSetup().setInterfaceTracking(true);
    });
    QTest::newRow("view factor file with a space") << ModelChange([](RModel &model)
    {
        model.getProblemSetup().getRadiationSetup().setViewFactorMatrixFile("/my models/view factors.vfm");
    });
}

void TestModelAscii::roundTrip()
{
    QFETCH(ModelChange,change);

    RModel model = createModel();
    change(model);
    RModel readModel;
    try
    {
        readModel = writeAndRead(model);
    }
    catch (const RError &error)
    {
        QFAIL(qPrintable(error.getMessage()));
    }
    const QJsonObject expected = model.toJson();
    const QJsonObject actual = readModel.toJson();
    for (const QString &key : expected.keys())
    {
        QVERIFY2(actual[key] == expected[key], qPrintable("Different value of " + key));
    }
}

void TestModelAscii::exactNumbers_data()
{
    QTest::addColumn<double>("value");

    QTest::newRow("zero") << 0.0;
    QTest::newRow("tenth") << 0.1;
    QTest::newRow("third") << -1.0/3.0;
    QTest::newRow("large integer") << 1234567890123.0;
    QTest::newRow("just above one") << 1.0 + std::numeric_limits<double>::epsilon();
    QTest::newRow("largest") << std::numeric_limits<double>::max();
    QTest::newRow("lowest") << std::numeric_limits<double>::lowest();
    QTest::newRow("smallest") << std::numeric_limits<double>::min();
    QTest::newRow("denormalized") << std::numeric_limits<double>::denorm_min();
}

//! Numbers are not rounded.
void TestModelAscii::exactNumbers()
{
    QFETCH(double,value);

    RModel model = createModel();
    model.getNode(1).set(value,1.0,value);
    RModel readModel = writeAndRead(model);
    QVERIFY(readModel.getNode(1).getX() == value);
    QVERIFY(readModel.getNode(1).getY() == 1.0);
    QVERIFY(readModel.getNode(1).getZ() == value);
}

//! Values which are not finite do not break reading of the values after them.
void TestModelAscii::nonFiniteNumbers()
{
    const double inf = std::numeric_limits<double>::infinity();

    RModel model = createModel();
    addVariable(model,R_VARIABLE_TEMPERATURE,"Temperature","K");
    model.getVariable(0).setValue(0,0,std::numeric_limits<double>::quiet_NaN());
    model.getVariable(0).setValue(0,1,inf);
    model.getVariable(0).setValue(0,2,-inf);
    RModel readModel = writeAndRead(model);
    QCOMPARE(readModel.getNVariables(), uint(1));
    QVERIFY(std::isnan(readModel.getVariable(0).getValue(0,0)));
    QCOMPARE(readModel.getVariable(0).getValue(0,1), inf);
    QCOMPARE(readModel.getVariable(0).getValue(0,2), -inf);
}

//! Text in the ASCII format cannot hold a double quote, it is replaced with two
//! apostrophes.
void TestModelAscii::doubleQuotes()
{
    RModel model = createModel();
    model.setName("Pipe 2\"");
    model.getSurface(0).setName("Face \"A\"");
    RModel readModel;
    try
    {
        readModel = writeAndRead(model);
    }
    catch (const RError &error)
    {
        QFAIL(qPrintable(error.getMessage()));
    }
    QCOMPARE(readModel.getName(), QString("Pipe 2''"));
    QCOMPARE(readModel.getNSurfaces(), uint(1));
    QCOMPARE(readModel.getSurface(0).getName(), QString("Face ''A''"));
    QCOMPARE(readModel.getNNodes(), uint(3));
}

QTEST_GUILESS_MAIN(TestModelAscii)

#include "tst_model_ascii.moc"
