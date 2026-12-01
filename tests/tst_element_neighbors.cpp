#include <QTest>

#include <algorithm>
#include <vector>

#include "rml_mesh_generator.h"
#include "rml_model.h"

//! Surface and volume neighbors found through shared nodes match a brute-force pairwise search.
class TestElementNeighbors : public QObject
{
    Q_OBJECT

    private:

        //! Expose protected neighbor search.
        class NeighborModel : public RModel
        {
            public:

                using RModel::RModel;
                using RModel::findSurfaceNeighbors;
                using RModel::findVolumeNeighbors;
        };

        //! Unit cube surface made of triangles.
        static NeighborModel createCubeModel()
        {
            NeighborModel model;
            const double nodes[8][3] = {{0,0,0},{1,0,0},{1,1,0},{0,1,0},{0,0,1},{1,0,1},{1,1,1},{0,1,1}};
            for (const auto &node : nodes)
            {
                model.addNode(RNode(node[0],node[1],node[2]));
            }

            model.addSurface(RSurface());
            const uint triangles[12][3] = {{0,2,1},{0,3,2},{4,5,6},{4,6,7},
                                           {0,1,5},{0,5,4},{1,2,6},{1,6,5},
                                           {2,3,7},{2,7,6},{3,0,4},{3,4,7}};
            for (const auto &triangle : triangles)
            {
                RElement element(R_ELEMENT_TRI1);
                for (uint i=0;i<3;i++)
                {
                    element.setNodeId(i,triangle[i]);
                }
                model.addElement(element,true,model.getEntityGroupID(R_ENTITY_GROUP_SURFACE,0));
            }
            return model;
        }

        static RMeshInput createMeshInput(double volumeConstraint, uint elementOrder)
        {
            RMeshInput meshInput;
            meshInput.setVerbose(false);
            meshInput.setKeepResults(false);
            meshInput.setReconstruct(false);
            meshInput.setVolumeConstraint(volumeConstraint);
            meshInput.setElementOrder(elementOrder);
            return meshInput;
        }

        //! Pairwise search using RElement::isNeighbor.
        static std::vector<RUVector> findBruteForce(const RModel &model, bool surface)
        {
            std::vector<RUVector> neigs(model.getNElements());
            for (uint i=0;i<model.getNElements();i++)
            {
                const RElementType type = model.getElement(i).getType();
                if (surface ? !R_ELEMENT_TYPE_IS_SURFACE(type) : !R_ELEMENT_TYPE_IS_VOLUME(type))
                {
                    continue;
                }
                for (uint j=i+1;j<model.getNElements();j++)
                {
                    if (model.getElement(i).isNeighbor(model.getElement(j)))
                    {
                        neigs[i].push_back(j);
                        neigs[j].push_back(i);
                    }
                }
            }
            for (RUVector &elementNeigs : neigs)
            {
                std::sort(elementNeigs.begin(),elementNeigs.end());
            }
            return neigs;
        }

        static void compare(const std::vector<RUVector> &found, const std::vector<RUVector> &expected)
        {
            QCOMPARE(found.size(),expected.size());
            for (size_t i=0;i<found.size();i++)
            {
                QCOMPARE(std::vector<uint>(found[i]),std::vector<uint>(expected[i]));
            }
        }

        static void verifyMesh(uint elementOrder)
        {
            NeighborModel model = createCubeModel();
            RMeshGenerator::generate(createMeshInput(0.005,elementOrder),model);
            QVERIFY(model.getNVolumes() > 0);

            compare(model.findSurfaceNeighbors(),findBruteForce(model,true));
            const std::vector<RUVector> volumeNeigs = model.findVolumeNeighbors();
            compare(volumeNeigs,findBruteForce(model,false));

            // Every tetrahedron has at most four face neighbors and at least one.
            for (uint i=0;i<model.getNElements();i++)
            {
                if (R_ELEMENT_TYPE_IS_VOLUME(model.getElement(i).getType()))
                {
                    QVERIFY(volumeNeigs[i].size() >= 1 && volumeNeigs[i].size() <= 4);
                }
            }
        }

    private slots:

        void cubeSurface();
        void firstOrderMesh();
        void secondOrderMesh();
};

void TestElementNeighbors::cubeSurface()
{
    NeighborModel model = createCubeModel();
    const std::vector<RUVector> neigs = model.findSurfaceNeighbors();
    compare(neigs,findBruteForce(model,true));
    for (const RUVector &elementNeigs : neigs)
    {
        QCOMPARE(elementNeigs.size(),size_t(3));
    }
    for (const RUVector &elementNeigs : model.findVolumeNeighbors())
    {
        QVERIFY(elementNeigs.empty());
    }
}

void TestElementNeighbors::firstOrderMesh()
{
    verifyMesh(1);
}

void TestElementNeighbors::secondOrderMesh()
{
    verifyMesh(2);
}

QTEST_APPLESS_MAIN(TestElementNeighbors)
#include "tst_element_neighbors.moc"
