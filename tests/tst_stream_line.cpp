#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QTest>

#include <array>
#include <cmath>
#include <functional>
#include <map>

#include "rml_file.h"
#include "rml_file_io.h"
#include "rml_model.h"
#include "rml_save_file.h"
#include "rml_stream_line_tracer.h"

//! Stream lines are compared with analytic solutions on a cube <-1,1>^3 made of tetrahedra.
class TestStreamLine : public QObject
{
    Q_OBJECT

    private:

        typedef std::function<RR3Vector(double,double,double)> Field;

        //! Expose protected neighbor search.
        class NeighborModel : public RModel
        {
            public:

                using RModel::RModel;
                using RModel::findVolumeNeighbors;
        };

        static NeighborModel createModel(uint n, RElementType type, bool twoMaterials = false, double distortion = 0.0)
        {
            NeighborModel model;
            QRandomGenerator random(1);
            for (uint k=0;k<=n;k++)
            {
                for (uint j=0;j<=n;j++)
                {
                    for (uint i=0;i<=n;i++)
                    {
                        // Only inner nodes are moved.
                        const bool inner = (i > 0 && i < n && j > 0 && j < n && k > 0 && k < n);
                        double d[3];
                        for (double &value : d)
                        {
                            value = inner ? distortion*(2.0*random.generateDouble()-1.0)*2.0/n : 0.0;
                        }
                        model.addNode(RNode(-1.0+2.0*i/n+d[0],-1.0+2.0*j/n+d[1],-1.0+2.0*k/n+d[2]));
                    }
                }
            }
            model.addVolume(RVolume());
            if (twoMaterials)
            {
                // The second material is at positive x.
                model.addVolume(RVolume());
                model.getVolume(1).getMaterial().add(RMaterialProperty(RMaterialProperty::Density));
            }

            // Each cell is split to six tetrahedra around its diagonal.
            const uint axes[6][3] = {{0,1,2},{1,2,0},{2,0,1},{0,2,1},{2,1,0},{1,0,2}};
            std::map<std::pair<uint,uint>,uint> midNodes;
            for (uint cell=0;cell<n*n*n;cell++)
            {
                for (uint t=0;t<6;t++)
                {
                    std::array<uint,3> position = {cell%n,(cell/n)%n,cell/(n*n)};
                    std::array<uint,4> corners;
                    for (uint c=0;c<4;c++)
                    {
                        corners[c] = position[0] + (n+1)*(position[1] + (n+1)*position[2]);
                        if (c < 3)
                        {
                            position[axes[t][c]]++;
                        }
                    }
                    if (t > 2)
                    {
                        // Keep positive volume.
                        std::swap(corners[1],corners[2]);
                    }
                    RElement element(type);
                    for (uint c=0;c<4;c++)
                    {
                        element.setNodeId(c,corners[c]);
                    }
                    for (uint m=4;m<element.size();m++)
                    {
                        uint c1, c2;
                        RElement::getMidEdgeNodeCorners(type,m-4,c1,c2);
                        const std::pair<uint,uint> key = std::minmax(corners[c1],corners[c2]);
                        if (midNodes.find(key) == midNodes.end())
                        {
                            const RNode n1 = model.getNode(key.first);
                            const RNode n2 = model.getNode(key.second);
                            midNodes[key] = model.getNNodes();
                            model.addNode(RNode(0.5*(n1.getX()+n2.getX()),0.5*(n1.getY()+n2.getY()),0.5*(n1.getZ()+n2.getZ())));
                        }
                        element.setNodeId(m,midNodes[key]);
                    }
                    model.addElement(element,true,model.getEntityGroupID(R_ENTITY_GROUP_VOLUME,twoMaterials && 2*(cell%n) >= n ? 1 : 0));
                }
            }
            model.setVolumeNeighbors(model.findVolumeNeighbors());
            return model;
        }

        static RStreamLine trace(NeighborModel &model, RVariableApplyType applyType, const Field &field, const RR3Vector &start)
        {
            const uint position = model.addVariable(RVariable(R_VARIABLE_VELOCITY,applyType));
            RVariable &rVariable = model.getVariable(position);
            const bool onNodes = (applyType == R_VARIABLE_APPLY_NODE);
            const uint nValues = onNodes ? model.getNNodes() : model.getNElements();
            rVariable.setApplyType(applyType);
            rVariable.resize(3,nValues);
            for (uint i=0;i<nValues;i++)
            {
                double x = 0.0, y = 0.0, z = 0.0;
                if (onNodes)
                {
                    x = model.getNode(i).getX();
                    y = model.getNode(i).getY();
                    z = model.getNode(i).getZ();
                }
                else
                {
                    model.getElement(i).findCenter(model.getNodes(),x,y,z);
                }
                const RR3Vector value = field(x,y,z);
                for (uint j=0;j<3;j++)
                {
                    rVariable.setValue(j,i,value[j]);
                }
            }

            RStreamLine streamLine;
            streamLine.setVariableType(R_VARIABLE_VELOCITY);
            streamLine.setPosition(start);
            model.createStreamLine(streamLine);
            return streamLine;
        }

        static RR3Vector endOf(const RStreamLine &streamLine)
        {
            return streamLine.back().at(1).toVector();
        }

        static double lengthOf(const RStreamLine &streamLine)
        {
            double length = 0.0;
            for (const RInterpolatedElement &segment : streamLine)
            {
                length += segment.at(0).getDistance(segment.at(1));
            }
            return length;
        }

        static bool isContinuous(const RStreamLine &streamLine)
        {
            for (uint i=1;i<streamLine.size();i++)
            {
                if (streamLine[i-1].at(1).getDistance(streamLine[i].at(0)) > 1.0e-6)
                {
                    return false;
                }
            }
            return true;
        }

    private slots:

        void uniformFlow_data();
        void uniformFlow();
        void rotationIsClosed_data();
        void rotationIsClosed();
        void hyperbolicFlow();
        void quadraticFieldOfSecondOrderElements();
        void endsAtSink();
        void lengthIsLimited();
        void elementFieldUniform();
        void elementFieldRotation_data();
        void elementFieldRotation();
        void elementFieldEndsAtSink();
        void elementFieldRefractsAtMaterialInterface();
        void elementFieldFollowsMaterialInterface();
        void zeroField();
    void lineWidth();
    void lineWidthFile_data();
    void lineWidthFile();
};

void TestStreamLine::uniformFlow_data()
{
    QTest::addColumn<QList<double>>("start");
    QTest::addColumn<QList<double>>("direction");
    QTest::addColumn<QList<double>>("end");

    QTest::newRow("inside of elements") << QList<double>{-0.93,-0.31,0.17} << QList<double>{1.0,0.1,0.05} << QList<double>{1.0,-0.117,0.2665};
    QTest::newRow("along element edges and through nodes") << QList<double>{-1.0,-1.0,-1.0} << QList<double>{1.0,1.0,1.0} << QList<double>{1.0,1.0,1.0};
    QTest::newRow("along element faces") << QList<double>{-1.0,-0.5,0.1} << QList<double>{1.0,0.0,0.0} << QList<double>{1.0,-0.5,0.1};
    QTest::newRow("on model boundary") << QList<double>{-0.9,-1.0,0.1} << QList<double>{1.0,0.0,0.0} << QList<double>{1.0,-1.0,0.1};
}

void TestStreamLine::uniformFlow()
{
    QFETCH(QList<double>,start);
    QFETCH(QList<double>,direction);
    QFETCH(QList<double>,end);

    NeighborModel model = createModel(4,R_ELEMENT_TETRA1);
    const RR3Vector v(direction[0],direction[1],direction[2]);
    const RStreamLine line = trace(model,R_VARIABLE_APPLY_NODE,[&v](double,double,double) { return v; },RR3Vector(start[0],start[1],start[2]));

    QVERIFY(!line.empty());
    QVERIFY(isContinuous(line));
    QVERIFY(RR3Vector::findDistance(endOf(line),RR3Vector(end[0],end[1],end[2])) < 1.0e-6);
}

void TestStreamLine::rotationIsClosed_data()
{
    QTest::addColumn<uint>("n");
    QTest::addColumn<int>("type");

    QTest::newRow("coarse") << 4u << int(R_ELEMENT_TETRA1);
    QTest::newRow("fine") << 10u << int(R_ELEMENT_TETRA1);
    QTest::newRow("second order") << 4u << int(R_ELEMENT_TETRA2);
}

void TestStreamLine::rotationIsClosed()
{
    QFETCH(uint,n);
    QFETCH(int,type);

    NeighborModel model = createModel(n,RElementType(type));
    const RStreamLine line = trace(model,R_VARIABLE_APPLY_NODE,[](double x, double y, double) { return RR3Vector(-y,x,0.0); },RR3Vector(0.7,0.0,0.13));

    QVERIFY(line.size() > 10);
    QVERIFY(isContinuous(line));
    double maxError = 0.0;
    for (const RInterpolatedElement &segment : line)
    {
        maxError = std::max(maxError,std::fabs(std::hypot(segment.at(1).getX(),segment.at(1).getY())-0.7));
        maxError = std::max(maxError,std::fabs(segment.at(1).getZ()-0.13));
    }
    QVERIFY2(maxError < 1.0e-4,qPrintable(QString::number(maxError)));

    // One turn only.
    QVERIFY(RR3Vector::findDistance(endOf(line),RR3Vector(0.7,0.0,0.13)) < 1.0e-9);
    QVERIFY(std::fabs(lengthOf(line)/(2.0*RConstants::pi*0.7)-1.0) < 1.0e-2);
}

void TestStreamLine::hyperbolicFlow()
{
    // Product of coordinates is constant along the line.
    NeighborModel model = createModel(5,R_ELEMENT_TETRA1);
    const RStreamLine line = trace(model,R_VARIABLE_APPLY_NODE,[](double x, double y, double) { return RR3Vector(x,-y,0.0); },RR3Vector(0.1,0.95,0.13));

    QVERIFY(!line.empty());
    for (const RInterpolatedElement &segment : line)
    {
        QVERIFY(std::fabs(segment.at(1).getX()*segment.at(1).getY()-0.095) < 1.0e-5);
    }
    QVERIFY(std::fabs(endOf(line)[0]-1.0) < 1.0e-6);
}

void TestStreamLine::quadraticFieldOfSecondOrderElements()
{
    // Line is y = x^3, which first order elements can not follow.
    NeighborModel model = createModel(3,R_ELEMENT_TETRA2);
    const RStreamLine line = trace(model,R_VARIABLE_APPLY_NODE,[](double x, double, double) { return RR3Vector(1.0,3.0*x*x,0.0); },RR3Vector(-0.9,-0.729,0.13));

    QVERIFY(!line.empty());
    for (const RInterpolatedElement &segment : line)
    {
        QVERIFY(std::fabs(std::pow(segment.at(1).getX(),3)-segment.at(1).getY()) < 1.0e-5);
    }
    QVERIFY(RR3Vector::findDistance(endOf(line),RR3Vector(1.0,1.0,0.13)) < 1.0e-4);
}

void TestStreamLine::endsAtSink()
{
    NeighborModel model = createModel(3,R_ELEMENT_TETRA1);
    const RStreamLine line = trace(model,R_VARIABLE_APPLY_NODE,[](double x, double y, double z) { return RR3Vector(0.1-x,0.05-y,0.02-z); },RR3Vector(0.8,-0.6,0.4));

    QVERIFY(!line.empty());
    QVERIFY(line.size() < 1000);
    QVERIFY(RR3Vector::findDistance(endOf(line),RR3Vector(0.1,0.05,0.02)) < 1.0e-4);
}

void TestStreamLine::lengthIsLimited()
{
    // Slowly rising helix which would leave the model after about 200 turns.
    // It rises by more than the distance at which a line is considered to be closed.
    NeighborModel model = createModel(4,R_ELEMENT_TETRA1);
    const RStreamLine line = trace(model,R_VARIABLE_APPLY_NODE,[](double x, double y, double) { return RR3Vector(-y,x,0.0015); },RR3Vector(0.5,0.0,-0.9));

    const double maxLength = RStreamLineTracer::findMaxLength(model);
    QVERIFY(line.size() <= RStreamLineTracer::maxSegments);
    QVERIFY(lengthOf(line) > 0.9*maxLength);
    QVERIFY(lengthOf(line) < 1.1*maxLength);
}

void TestStreamLine::elementFieldUniform()
{
    NeighborModel model = createModel(4,R_ELEMENT_TETRA1);
    const RStreamLine line = trace(model,R_VARIABLE_APPLY_ELEMENT,[](double,double,double) { return RR3Vector(1.0,0.1,0.05); },RR3Vector(-0.93,-0.31,0.17));

    QVERIFY(!line.empty());
    QVERIFY(isContinuous(line));
    QVERIFY(RR3Vector::findDistance(endOf(line),RR3Vector(1.0,-0.117,0.2665)) < 1.0e-6);
}

void TestStreamLine::elementFieldRotation_data()
{
    QTest::addColumn<uint>("n");
    QTest::addColumn<int>("type");
    QTest::addColumn<double>("distortion");
    QTest::addColumn<bool>("linear");
    QTest::addColumn<double>("tolerance");

    // Linear field is averaged exactly on any mesh.
    QTest::newRow("regular") << 6u << int(R_ELEMENT_TETRA1) << 0.0 << true << 1.0e-6;
    QTest::newRow("second order") << 6u << int(R_ELEMENT_TETRA2) << 0.0 << true << 1.0e-6;
    QTest::newRow("distorted") << 8u << int(R_ELEMENT_TETRA1) << 0.2 << true << 1.0e-6;
    QTest::newRow("distorted fine") << 16u << int(R_ELEMENT_TETRA1) << 0.2 << true << 1.0e-6;
    // Error of a nonlinear field falls with the square of element size, with a plain average it would only halve.
    QTest::newRow("nonlinear distorted") << 8u << int(R_ELEMENT_TETRA1) << 0.2 << false << 0.12;
    QTest::newRow("nonlinear distorted fine") << 16u << int(R_ELEMENT_TETRA1) << 0.2 << false << 0.035;
}

void TestStreamLine::elementFieldRotation()
{
    QFETCH(uint,n);
    QFETCH(int,type);
    QFETCH(double,distortion);
    QFETCH(bool,linear);
    QFETCH(double,tolerance);

    NeighborModel model = createModel(n,RElementType(type),false,distortion);
    const RStreamLine line = trace(model,R_VARIABLE_APPLY_ELEMENT,[linear](double x, double y, double)
    {
        // Lines of both fields are circles.
        const double speed = linear ? 1.0 : 1.0+4.0*x*x*(1.0+y);
        return RR3Vector(-y*speed,x*speed,0.0);
    },RR3Vector(0.5,0.0,0.03));

    // Error is checked during the first turn.
    QVERIFY(isContinuous(line));
    double maxError = 0.0;
    double angle = 0.0;
    for (const RInterpolatedElement &segment : line)
    {
        const RR3Vector a = segment.at(0).toVector();
        const RR3Vector b = segment.at(1).toVector();
        angle += std::atan2(a[0]*b[1]-a[1]*b[0],a[0]*b[0]+a[1]*b[1]);
        maxError = std::max(maxError,std::fabs(std::hypot(b[0],b[1])/0.5-1.0));
        if (angle > 2.0*RConstants::pi)
        {
            break;
        }
    }
    qInfo("Error of radius: %g",maxError);
    QVERIFY(angle > 2.0*RConstants::pi-0.01);
    QVERIFY(maxError < tolerance);
}

void TestStreamLine::elementFieldEndsAtSink()
{
    // This line used to be trapped between elements and never ended.
    NeighborModel model = createModel(4,R_ELEMENT_TETRA1);
    const RStreamLine line = trace(model,R_VARIABLE_APPLY_ELEMENT,[](double x, double y, double z) { return RR3Vector(-y-0.5*x,x-0.5*y,-z); },RR3Vector(0.53,0.11,0.17));

    QVERIFY(!line.empty());
    QVERIFY(isContinuous(line));
    QVERIFY(line.size() < 5000);
    QVERIFY(RR3Vector::findDistance(endOf(line),RR3Vector(0.0,0.0,0.0)) < 1.0e-2);
}

void TestStreamLine::elementFieldRefractsAtMaterialInterface()
{
    // Vectors of different materials are not averaged, so the line is straight up to the interface.
    NeighborModel model = createModel(4,R_ELEMENT_TETRA1,true);
    const RStreamLine line = trace(model,R_VARIABLE_APPLY_ELEMENT,[](double x, double, double) { return x < 0.0 ? RR3Vector(1.0,0.5,0.0) : RR3Vector(1.0,-0.25,0.0); },RR3Vector(-0.95,-0.31,0.17));

    QVERIFY(!line.empty());
    QVERIFY(isContinuous(line));
    for (const RInterpolatedElement &segment : line)
    {
        const double x = segment.at(1).getX();
        const double y = x < 0.0 ? 0.165+0.5*x : 0.165-0.25*x;
        QVERIFY(std::fabs(segment.at(1).getY()-y) < 1.0e-6);
    }
    QVERIFY(std::fabs(endOf(line)[0]-1.0) < 1.0e-6);
}

void TestStreamLine::elementFieldFollowsMaterialInterface()
{
    // Vectors of both materials point to the interface, so the line can only continue along it.
    NeighborModel model = createModel(4,R_ELEMENT_TETRA1,true);
    const RStreamLine line = trace(model,R_VARIABLE_APPLY_ELEMENT,[](double x, double, double) { return x < 0.0 ? RR3Vector(1.0,0.5,0.1) : RR3Vector(-1.0,0.5,0.1); },RR3Vector(-0.6,-0.71,-0.33));

    QVERIFY(!line.empty());
    QVERIFY(isContinuous(line));
    // Interface is reached at y = -0.41, z = -0.27.
    QVERIFY(RR3Vector::findDistance(endOf(line),RR3Vector(0.0,1.0,0.012)) < 1.0e-6);
}

void TestStreamLine::zeroField()
{
    NeighborModel model = createModel(2,R_ELEMENT_TETRA1);
    const RStreamLine line = trace(model,R_VARIABLE_APPLY_NODE,[](double,double,double) { return RR3Vector(0.0,0.0,0.0); },RR3Vector(0.3,0.2,0.1));
    QVERIFY(line.empty());
}

void TestStreamLine::lineWidth()
{
    RStreamLine line;
    QCOMPARE(line.getLineWidth(), 1u);
    line.setLineWidth(0);
    QCOMPARE(line.getLineWidth(), uint(RStreamLine::minLineWidth));
    line.setLineWidth(1000);
    QCOMPARE(line.getLineWidth(), uint(RStreamLine::maxLineWidth));
    line.setLineWidth(7);

    const RStreamLine copied(line);
    QCOMPARE(copied.getLineWidth(), 7u);
    RStreamLine assigned;
    assigned = line;
    QCOMPARE(assigned.getLineWidth(), 7u);
}

void TestStreamLine::lineWidthFile_data()
{
    QTest::addColumn<bool>("binary");
    QTest::addColumn<bool>("oldVersion");

    QTest::newRow("binary") << true << false;
    QTest::newRow("ascii") << false << false;
    QTest::newRow("binary, version 1.5.0") << true << true;
    QTest::newRow("ascii, version 1.5.0") << false << true;
}

void TestStreamLine::lineWidthFile()
{
    QFETCH(bool, binary);
    QFETCH(bool, oldVersion);

    // Version 1.5.0 does not save the width, so data which follows must not be consumed.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString fileName = dir.filePath("stream_line.dat");

    RStreamLine line;
    line.setVariableType(R_VARIABLE_VELOCITY);
    line.setPosition(RR3Vector(0.1,0.2,0.3));
    line.setLineWidth(7);
    const int sentinel = 12345;
    {
        RSaveFile file(fileName,binary ? RSaveFile::BINARY : RSaveFile::ASCII);
        QVERIFY(file.open(binary ? QIODevice::WriteOnly : (QIODevice::WriteOnly | QIODevice::Text)));
        if (oldVersion)
        {
            const REntityGroup &rEntityGroup = line;
            binary ? RFileIO::writeBinary(file,rEntityGroup) : RFileIO::writeAscii(file,rEntityGroup);
            binary ? RFileIO::writeBinary(file,line.getVariableType()) : RFileIO::writeAscii(file,line.getVariableType());
            binary ? RFileIO::writeBinary(file,line.getPosition()) : RFileIO::writeAscii(file,line.getPosition());
        }
        else
        {
            binary ? RFileIO::writeBinary(file,line) : RFileIO::writeAscii(file,line);
        }
        binary ? RFileIO::writeBinary(file,sentinel) : RFileIO::writeAscii(file,sentinel);
        QVERIFY(file.commit());
    }

    RFile file(fileName,binary ? RFile::BINARY : RFile::ASCII);
    QVERIFY(file.open(binary ? QIODevice::ReadOnly : (QIODevice::ReadOnly | QIODevice::Text)));
    file.setVersion(oldVersion ? RVersion(1,5,0) : RModel::version);

    RStreamLine readLine;
    int readSentinel = 0;
    binary ? RFileIO::readBinary(file,readLine) : RFileIO::readAscii(file,readLine);
    binary ? RFileIO::readBinary(file,readSentinel) : RFileIO::readAscii(file,readSentinel);

    QCOMPARE(readLine.getVariableType(), R_VARIABLE_VELOCITY);
    QVERIFY(RR3Vector::findDistance(readLine.getPosition(),line.getPosition()) < 1.0e-6);
    QCOMPARE(readLine.getLineWidth(), oldVersion ? 1u : 7u);
    QCOMPARE(readSentinel, sentinel);
}

QTEST_APPLESS_MAIN(TestStreamLine)

#include "tst_stream_line.moc"
