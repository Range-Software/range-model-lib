#include <QTemporaryDir>
#include <QTest>

#include <algorithm>

#include "rml_boundary_condition.h"
#include "rml_model.h"

class TestBoundaryCondition : public QObject
{
    Q_OBJECT

private slots:

    void volumeFractionIsSavedWithModel_data();
    void volumeFractionIsSavedWithModel();
    void volumeFractionHasNoConflicts();

};

void TestBoundaryCondition::volumeFractionIsSavedWithModel_data()
{
    QTest::addColumn<QString>("suffix");

    QTest::newRow("binary") << "rbm";
    QTest::newRow("ascii") << "ram";
    QTest::newRow("json") << "json";
}

void TestBoundaryCondition::volumeFractionIsSavedWithModel()
{
    QFETCH(QString,suffix);

    RModel model;
    model.addNode(RNode(0.0,0.0,0.0));
    model.addNode(RNode(1.0,0.0,0.0));
    model.addNode(RNode(0.0,1.0,0.0));
    RElement element(R_ELEMENT_TRI1);
    for (uint i=0;i<element.size();i++)
    {
        element.setNodeId(i,i);
    }
    model.addElement(element,true,0);

    RBoundaryCondition condition(R_BOUNDARY_CONDITION_VOLUME_FRACTION);
    QCOMPARE(condition.size(),1u);
    QCOMPARE(condition.getComponent(0).getType(),R_VARIABLE_VOF);
    condition.getComponent(0).add(0.0,100.0);
    condition.getComponent(0).add(5.0,0.0);
    model.getSurface(0).addBoundaryCondition(condition);

    QTemporaryDir directory;
    const QString fileName = model.write(directory.filePath("model." + suffix));
    RModel readModel;
    readModel.read(fileName);

    QVERIFY(readModel.getSurface(0).hasBoundaryCondition(R_BOUNDARY_CONDITION_VOLUME_FRACTION));
    const RConditionComponent &component = readModel.getSurface(0).getBoundaryCondition(R_BOUNDARY_CONDITION_VOLUME_FRACTION).getComponent(0);
    QCOMPARE(component.getType(),R_VARIABLE_VOF);
    QCOMPARE(component.get(0.0),100.0);
    QCOMPARE(component.get(5.0),0.0);
}

//! It is used together with the condition which lets the fluid in.
void TestBoundaryCondition::volumeFractionHasNoConflicts()
{
    const auto conflicts = [](RBoundaryConditionType type, RBoundaryConditionType other)
    {
        const std::vector<RBoundaryConditionType> types = RBoundaryCondition::getConflictTypes(R_PROBLEM_FLUID,type);
        return std::find(types.begin(),types.end(),other) != types.end();
    };
    QVERIFY(RBoundaryCondition::getConflictTypes(R_PROBLEM_FLUID,R_BOUNDARY_CONDITION_VOLUME_FRACTION).empty());
    QVERIFY(!conflicts(R_BOUNDARY_CONDITION_INFLOW_VELOCITY,R_BOUNDARY_CONDITION_VOLUME_FRACTION));
    QVERIFY(!conflicts(R_BOUNDARY_CONDITION_INFLOW_VELOCITY,R_BOUNDARY_CONDITION_INFLOW_VELOCITY));
    QVERIFY(conflicts(R_BOUNDARY_CONDITION_INFLOW_VELOCITY,R_BOUNDARY_CONDITION_WALL));
}

QTEST_MAIN(TestBoundaryCondition)

#include "tst_boundary_condition.moc"
