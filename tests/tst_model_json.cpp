#include <cmath>
#include <limits>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

#include "rml_model.h"

class TestModelJson : public QObject
{
    Q_OBJECT

private slots:

    void emptyObject();
    void roundTrip();
    void nonFiniteValues();
    void invalidValues();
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

QTEST_APPLESS_MAIN(TestModelJson)

#include "tst_model_json.moc"
