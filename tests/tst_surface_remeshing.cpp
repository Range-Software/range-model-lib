#include <QTest>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <vector>

#include "rml_model.h"
#include "rml_surface_remesher.h"

class TestSurfaceRemeshing : public QObject
{
    Q_OBJECT

    private:

        static void addTriangle(RModel &model, uint n1, uint n2, uint n3, uint surfaceID)
        {
            RElement element(R_ELEMENT_TRI1);
            element.setNodeId(0,n1);
            element.setNodeId(1,n2);
            element.setNodeId(2,n3);
            model.addElement(element,true,surfaceID);
        }

        //! Closed cylinder along z axis, its side is made of strips over the whole length.
        static void buildCylinder(RModel &model, uint n, double radius, double length, uint sideID, uint bottomID, uint topID)
        {
            for (uint j=0;j<2;j++)
            {
                for (uint i=0;i<n;i++)
                {
                    const double angle = 2.0 * RConstants::pi * double(i) / double(n);
                    model.addNode(RNode(radius*std::cos(angle),radius*std::sin(angle),double(j)*length));
                }
            }
            model.addNode(RNode(0,0,0));
            model.addNode(RNode(0,0,length));
            for (uint i=0;i<n;i++)
            {
                const uint k = (i + 1) % n;
                addTriangle(model,i,k,n+k,sideID);
                addTriangle(model,i,n+k,n+i,sideID);
            }
            for (uint i=0;i<n;i++)
            {
                addTriangle(model,2*n,(i+1)%n,i,bottomID);
            }
            for (uint i=0;i<n;i++)
            {
                addTriangle(model,2*n+1,n+i,n+(i+1)%n,topID);
            }
        }

        static double enclosedVolume(const RModel &model)
        {
            double volume = 0.0;
            for (uint i=0;i<model.getNElements();i++)
            {
                const RElement &element = model.getElement(i);
                if (element.getType() != R_ELEMENT_TRI1)
                {
                    continue;
                }
                const RR3Vector a = model.getNode(element.getNodeId(0)).toVector();
                const RR3Vector b = model.getNode(element.getNodeId(1)).toVector();
                const RR3Vector c = model.getNode(element.getNodeId(2)).toVector();
                RR3Vector n;
                RR3Vector::cross(b,c,n);
                volume += RR3Vector::dot(a,n) / 6.0;
            }
            return volume;
        }

        //! Every edge is shared by two triangles traversing it in opposite directions.
        static bool isClosed(const RModel &model)
        {
            std::map<std::pair<uint,uint>,int> edges;
            for (uint i=0;i<model.getNElements();i++)
            {
                const RElement &element = model.getElement(i);
                if (element.getType() != R_ELEMENT_TRI1)
                {
                    return false;
                }
                for (uint k=0;k<3;k++)
                {
                    if (++edges[{element.getNodeId(k),element.getNodeId((k+1)%3)}] > 1)
                    {
                        return false;
                    }
                }
            }
            for (const auto &edge : edges)
            {
                if (edges.find({edge.first.second,edge.first.first}) == edges.end())
                {
                    return false;
                }
            }
            return true;
        }

        static double minimumAngle(const RModel &model)
        {
            double angle = RConstants::pi;
            for (uint i=0;i<model.getNElements();i++)
            {
                angle = std::min(angle,model.findElementMinAngle(i));
            }
            return R_RAD_TO_DEG(angle);
        }

        //! Nodes and edge midpoints of the side are within distance of the cylinder with n strips.
        static bool isOnCylinder(const RModel &model, uint surfaceID, double radius, uint n, double distance)
        {
            const double inner = radius * std::cos(RConstants::pi / double(n)) - distance;
            const RSurface &surface = model.getSurface(surfaceID);
            for (uint i=0;i<surface.size();i++)
            {
                const RElement &element = model.getElement(surface.get(i));
                for (uint k=0;k<3;k++)
                {
                    const RNode &a = model.getNode(element.getNodeId(k));
                    const RNode &b = model.getNode(element.getNodeId((k+1)%3));
                    const double ra = std::hypot(a.getX(),a.getY());
                    const double rm = std::hypot(0.5*(a.getX()+b.getX()),0.5*(a.getY()+b.getY()));
                    if (ra < inner || ra > radius + distance || rm < inner || rm > radius + distance)
                    {
                        return false;
                    }
                }
            }
            return true;
        }

    private slots:

        void cylinderStripsAreRemeshed()
        {
            RModel model;
            buildCylinder(model,60,0.1,2.0,0,1,2);
            QVERIFY(isClosed(model));
            QVERIFY(minimumAngle(model) < 1.0);
            const double volume = enclosedVolume(model);

            RSurfaceRemesher::Options options;
            options.minEdgeLength = 0.02;
            options.maxEdgeLength = 0.1;
            options.maxDeviation = 0.002;
            const RSurfaceRemesher::Statistics statistics = model.remeshSurfaces({0,1,2},options);

            QCOMPARE(statistics.nOutputTriangles,model.getNElements());
            QVERIFY(isClosed(model));
            // No slivers and mostly well shaped triangles.
            QVERIFY2(minimumAngle(model) > 5.0,qPrintable(QString::number(minimumAngle(model))));
            std::vector<double> angles;
            for (uint i=0;i<model.getNElements();i++)
            {
                angles.push_back(R_RAD_TO_DEG(model.findElementMinAngle(i)));
            }
            std::sort(angles.begin(),angles.end());
            QVERIFY2(angles[angles.size()/2] > 40.0,qPrintable(QString::number(angles[angles.size()/2])));
            QVERIFY2(std::abs(enclosedVolume(model) / volume - 1.0) < 0.02,qPrintable(QString::number(enclosedVolume(model) / volume)));
            QVERIFY(isOnCylinder(model,0,0.1,60,0.002));
            QCOMPARE(model.findIntersectedElements().size(),qsizetype(0));

            // Surfaces keep their place - caps are planar and rims are still shared.
            QCOMPARE(model.getNSurfaces(),3u);
            for (uint s=1;s<3;s++)
            {
                const RSurface &surface = model.getSurface(s);
                QVERIFY(surface.size() > 0);
                for (uint i=0;i<surface.size();i++)
                {
                    for (uint k=0;k<3;k++)
                    {
                        QVERIFY(std::abs(model.getNode(model.getElement(surface.get(i)).getNodeId(k)).getZ() - (s == 1 ? 0.0 : 2.0)) < 1.0e-12);
                    }
                }
            }
        }

        void sharpEdgesArePreserved()
        {
            // Box 1 x 1 x 1 made of 12 triangles in a single surface.
            RModel model;
            for (uint i=0;i<8;i++)
            {
                model.addNode(RNode(double(i & 1),double((i >> 1) & 1),double((i >> 2) & 1)));
            }
            const uint quads[6][4] = {{0,2,3,1},{4,5,7,6},{0,1,5,4},{2,6,7,3},{0,4,6,2},{1,3,7,5}};
            for (const uint (&q)[4] : quads)
            {
                addTriangle(model,q[0],q[1],q[2],0);
                addTriangle(model,q[0],q[2],q[3],0);
            }
            QVERIFY(isClosed(model));

            RSurfaceRemesher::Options options;
            options.minEdgeLength = 0.2;
            options.maxEdgeLength = 0.2;
            options.maxDeviation = 0.01;
            model.remeshSurfaces({0},options);

            QVERIFY(isClosed(model));
            QVERIFY(model.getNElements() > 100);
            QVERIFY(minimumAngle(model) > 20.0);
            QVERIFY(std::abs(enclosedVolume(model) - 1.0) < 1.0e-9);
        }

        void unselectedSurfaceIsPreserved()
        {
            RModel model;
            buildCylinder(model,40,0.1,1.0,0,1,2);
            const uint nBottom = model.getSurface(1).size();

            RSurfaceRemesher::Options options;
            options.minEdgeLength = 0.02;
            options.maxEdgeLength = 0.05;
            options.maxDeviation = 0.002;
            model.remeshSurfaces({0},options);

            QCOMPARE(model.getSurface(1).size(),nBottom);
            QCOMPARE(model.getSurface(2).size(),nBottom);
            QVERIFY(isClosed(model));
            QVERIFY(model.getSurface(0).size() > 80);
        }

        void thinPlateDoesNotCollapse()
        {
            // Deviation is larger than thickness of the plate.
            RModel model;
            buildCylinder(model,40,1.0,0.01,0,1,2);
            const double volume = enclosedVolume(model);

            RSurfaceRemesher::Options options;
            options.minEdgeLength = 0.1;
            options.maxEdgeLength = 0.3;
            options.maxDeviation = 0.02;
            model.remeshSurfaces({0,1,2},options);

            QVERIFY(isClosed(model));
            QCOMPARE(model.findIntersectedElements().size(),qsizetype(0));
            QVERIFY(std::abs(enclosedVolume(model) / volume - 1.0) < 0.1);
        }

        void spikeIsNotLost()
        {
            // Spike of a plate is thinner than maximum deviation but much higher.
            RModel model;
            const double w = 0.004;
            model.addNode(RNode(-1,-1,0));
            model.addNode(RNode(1,-1,0));
            model.addNode(RNode(1,1,0));
            model.addNode(RNode(-1,1,0));
            model.addNode(RNode(-w,-w,0));
            model.addNode(RNode(w,-w,0));
            model.addNode(RNode(w,w,0));
            model.addNode(RNode(-w,w,0));
            model.addNode(RNode(0,0,0.5));
            for (uint i=0;i<4;i++)
            {
                const uint k = (i + 1) % 4;
                addTriangle(model,i,k,4+k,0);
                addTriangle(model,i,4+k,4+i,0);
                addTriangle(model,4+i,4+k,8,0);
            }
            RSurfaceRemesher::Options options;
            options.minEdgeLength = 0.1;
            options.maxEdgeLength = 0.2;
            options.maxDeviation = 0.01;
            options.featureAngle = RConstants::pi;
            model.remeshSurfaces({0},options);

            double height = 0.0;
            for (uint i=0;i<model.getNNodes();i++)
            {
                height = std::max(height,model.getNode(i).getZ());
            }
            QVERIFY2(height > 0.49,qPrintable(QString::number(height)));
        }

        void volumeElementsAreRejected()
        {
            RModel model;
            model.addNode(RNode(0,0,0));
            model.addNode(RNode(1,0,0));
            model.addNode(RNode(0,1,0));
            model.addNode(RNode(0,0,1));
            addTriangle(model,0,2,1,0);
            RElement tetra(R_ELEMENT_TETRA1);
            for (uint i=0;i<4;i++)
            {
                tetra.setNodeId(i,i);
            }
            model.addElement(tetra,true,0);
            QVERIFY_THROWS_EXCEPTION(RError,model.remeshSurfaces({0}));
        }

        void fixSliversKeepsShape()
        {
            RModel model;
            buildCylinder(model,120,0.1,2.0,0,1,2);
            const double volume = enclosedVolume(model);
            const uint nSlivers = uint(model.findSliverElements(R_DEG_TO_RAD(5.0)).size());
            QVERIFY(nSlivers > 0);

            uint nRemaining = 0;
            const uint nFixed = model.fixSliverElements(R_DEG_TO_RAD(5.0),0.002,&nRemaining);
            QVERIFY(nFixed > 0);
            QCOMPARE(nRemaining,uint(model.findSliverElements(R_DEG_TO_RAD(5.0)).size()));
            QVERIFY(nRemaining < nSlivers);
            QVERIFY(isClosed(model));
            QCOMPARE(model.getNLines(),0u);
            QVERIFY(std::abs(enclosedVolume(model) / volume - 1.0) < 0.04);
            QVERIFY(isOnCylinder(model,0,0.1,120,0.002));
        }

        void fixSliversMergesCoincidentNodes()
        {
            // Unit square with a zero length edge inside.
            RModel model;
            model.addNode(RNode(0,0,0));
            model.addNode(RNode(1,0,0));
            model.addNode(RNode(1,1,0));
            model.addNode(RNode(0,1,0));
            model.addNode(RNode(0.5,0.5,0));
            model.addNode(RNode(0.5,0.5,0));
            addTriangle(model,0,1,4,0);
            addTriangle(model,1,5,4,0);
            addTriangle(model,1,2,5,0);
            addTriangle(model,2,3,5,0);
            addTriangle(model,3,4,5,0);
            addTriangle(model,3,0,4,0);

            uint nRemaining = 1;
            QCOMPARE(model.fixSliverElements(R_DEG_TO_RAD(5.0),0.0,&nRemaining),2u);
            QCOMPARE(nRemaining,0u);
            QCOMPARE(model.getNElements(),4u);
            QCOMPARE(model.getNNodes(),5u);
            QCOMPARE(model.getNLines(),0u);
        }

        void coarsenKeepsSurfaceClosed()
        {
            RModel model;
            buildCylinder(model,120,0.1,0.5,0,1,2);
            const uint nElements = model.getNElements();
            const double volume = enclosedVolume(model);

            uint nRemaining = 0;
            const uint nRemoved = model.coarsenSurfaceElements({0,1,2},0.02,0.0,&nRemaining);
            QVERIFY(nRemoved > 0);
            QCOMPARE(model.getNElements(),nElements - nRemoved);
            QVERIFY(isClosed(model));
            QVERIFY(std::abs(enclosedVolume(model) / volume - 1.0) < 0.05);
            QCOMPARE(model.findIntersectedElements().size(),qsizetype(0));
            QCOMPARE(nRemaining,0u);
        }

        void connectingRod()
        {
            const QString fileName = QFINDTESTDATA("../../fea/data/Connecting_Rod.rbm");
            if (fileName.isEmpty())
            {
                QSKIP("Model file is not available.");
            }
            RModel original;
            original.read(fileName);
            const double volume = enclosedVolume(original);
            std::vector<uint> surfaceIDs;
            for (uint i=0;i<original.getNSurfaces();i++)
            {
                surfaceIDs.push_back(i);
            }

            RModel remeshed(original);
            remeshed.remeshSurfaces(surfaceIDs);
            QVERIFY(isClosed(remeshed));
            QCOMPARE(remeshed.findSliverElements(R_DEG_TO_RAD(5.0)).size(),qsizetype(0));
            QVERIFY(std::abs(enclosedVolume(remeshed) / volume - 1.0) < 0.005);
            QCOMPARE(remeshed.findIntersectedElements().size(),qsizetype(0));

            RModel fixedModel(original);
            uint nRemaining = 0;
            QVERIFY(fixedModel.fixSliverElements(R_DEG_TO_RAD(5.0),0.0,&nRemaining) > 0);
            QVERIFY(nRemaining < 562);
            QVERIFY(isClosed(fixedModel));
            QVERIFY(std::abs(enclosedVolume(fixedModel) / volume - 1.0) < 0.01);
            QCOMPARE(fixedModel.findIntersectedElements().size(),qsizetype(0));

            // Narrow strips of fillets are not split to more slivers.
            RModel reconstructed(original);
            RSurfaceReconstructor::Options options;
            options.refine = true;
            options.maxEdgeLength = 0.05;
            QVERIFY(reconstructed.reconstructSurfaces(surfaceIDs,options).nUnsplitStrips > 0);
            QVERIFY(reconstructed.findSliverElements(R_DEG_TO_RAD(5.0)).size() <= original.findSliverElements(R_DEG_TO_RAD(5.0)).size());
            QVERIFY(isClosed(reconstructed));

            RModel coarsened(original);
            QVERIFY(coarsened.coarsenSurfaceElements(surfaceIDs,0.02,0.0) > 0);
            QVERIFY(isClosed(coarsened));
            QVERIFY(std::abs(enclosedVolume(coarsened) / volume - 1.0) < 0.02);
            QCOMPARE(coarsened.findIntersectedElements().size(),qsizetype(0));
        }

};

QTEST_GUILESS_MAIN(TestSurfaceRemeshing)
#include "tst_surface_remeshing.moc"
