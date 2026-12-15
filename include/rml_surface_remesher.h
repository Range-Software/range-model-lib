#ifndef RML_SURFACE_REMESHER_H
#define RML_SURFACE_REMESHER_H

#include <array>
#include <cstdint>
#include <memory>
#include <unordered_set>
#include <utility>
#include <vector>

#include "rml_node.h"
#include "rml_surface_reconstructor.h"

//! Remeshing of triangulated surfaces.
//!
//! Unlike RSurfaceReconstructor, which keeps existing nodes and can merge only planar
//! regions, the remesher replaces the triangulation of curved surfaces as well: edges
//! are split, collapsed and flipped and nodes are moved along the original surface.
//!
//! Shape is preserved by following rules, checked before every single change:
//!  - every point of a new triangle is within maximum deviation of the original
//!    surface of the same ID, facing the same side,
//!  - feature lines (boundaries, surface interfaces, non-manifold edges, locked edges and
//!    edges with dihedral angle above feature angle) stay feature lines and stay within
//!    maximum deviation of the original ones, their corners are never moved,
//!  - an edge is collapsed only if topology of the surface is not changed.
//! Parts of the original surface which would be further than maximum deviation from the
//! result (e.g. thin spikes) or which would create new self-intersections are kept
//! unchanged and the operation is repeated.
//!
//! Locked nodes and edges (shared with elements outside of the processed set) are preserved.
class RSurfaceRemesher
{

    public:

        typedef RSurfaceReconstructor::Triangle Triangle;
        typedef std::array<double,3> Vec;

        //! Remeshing options.
        struct Options
        {
            //! Default feature angle [deg].
            static constexpr double DefaultFeatureAngle = 30.0;
            //! Default ratios of lengths to the diagonal of bounding box.
            static constexpr double DefaultMaxEdgeLengthRatio = 0.035;
            static constexpr double DefaultMinEdgeLengthRatio = 0.006;
            static constexpr double DefaultMaxDeviationRatio = 0.001;

            //! Target edge length in strongly curved areas.
            //! Zero or negative value means automatic.
            double minEdgeLength;
            //! Target edge length in flat areas.
            //! Zero or negative value means automatic.
            double maxEdgeLength;
            //! Maximum distance between original and new surface.
            //! Zero or negative value means automatic.
            double maxDeviation;
            //! Edges with angle [rad] between normals of their triangles above this value are preserved.
            double featureAngle;
            //! Number of remeshing iterations.
            uint nIterations;

            //! Constructor - default values.
            Options();

            //! Replace automatic values by values relative to the size (diagonal) of the surface.
            void resolve(double diagonal);
        };

        //! Statistics.
        struct Statistics
        {
            //! Number of input triangles.
            uint nInputTriangles = 0;
            //! Number of output triangles.
            uint nOutputTriangles = 0;
            //! Number of split edges.
            uint nSplitEdges = 0;
            //! Number of collapsed edges.
            uint nCollapsedEdges = 0;
            //! Number of flipped edges.
            uint nFlippedEdges = 0;
            //! Number of input triangles kept unchanged to preserve shape or to avoid new self-intersections.
            uint nFrozenTriangles = 0;
            //! Number of triangles which should have been removed but shape would not be preserved
            //! (slivers when fixing slivers, small triangles when coarsening).
            uint nRemaining = 0;
            //! Maximum deviation used.
            double maxDeviation = 0.0;
        };

    protected:

        //! Operation.
        enum class Operation
        {
            Remesh,
            FixSlivers,
            Coarsen
        };

        //! Bounding box hierarchy over original triangles or feature line segments.
        class Tree;

        struct Tri
        {
            std::array<int,3> v;
            uint surfaceID;
            bool alive;
        };

        //! Model nodes.
        const std::vector<RNode> &nodes;
        std::vector<Triangle> inputTriangles;
        std::vector<bool> inputLockedNodes;
        std::vector<std::pair<uint,uint>> inputLockedEdges;
        Options options;
        Operation operation;
        //! Limits of removed elements.
        double sliverAngle;
        double smallLength;
        double smallArea;
        //! Features limit only which vertex is kept (coarsening), not whether dihedral edge is kept.
        bool softFeatures;

        //! Original geometry.
        std::vector<std::array<Vec,3>> originalTriangles;
        std::vector<Vec> originalNormals;
        std::vector<uint> originalSurfaceIDs;
        std::vector<std::array<Vec,3>> originalLines;
        //! Target edge lengths given by curvature at edges of original triangles.
        std::vector<std::array<double,3>> originalSizes;
        std::shared_ptr<Tree> triangleTree;
        std::shared_ptr<Tree> lineTree;

        //! Working mesh.
        std::vector<Vec> points;
        std::vector<uint> vertexNodeIDs;
        //! Fixed vertices - locked, corners of feature lines.
        std::vector<char> corners;
        //! Target edge length at vertices.
        std::vector<double> sizes;
        std::vector<Tri> tris;
        //! Original triangles of working triangles - valid only until the first change.
        std::vector<int> triOriginals;
        std::vector<std::vector<int>> vertexTris;
        //! Original nodes represented by each triangle - they must stay within maximum deviation of it.
        std::vector<std::vector<Vec>> triNodes;
        std::unordered_set<uint64_t> lockedEdges;
        std::unordered_set<uint64_t> features;

        //! Resulting nodes.
        std::vector<std::pair<uint,RNode>> movedNodes;
        std::vector<RNode> newNodes;

    public:

        //! Constructor.
        //! Nodes must stay valid during the life of the remesher.
        //! lockedNodes is indexed by node ID (may be shorter than nodes - missing means unlocked).
        //! lockedEdges are pairs of node IDs.
        RSurfaceRemesher(const std::vector<RNode> &nodes,
                         const std::vector<Triangle> &triangles,
                         const std::vector<bool> &lockedNodes,
                         const std::vector<std::pair<uint,uint>> &lockedEdges,
                         const Options &options = Options());

        //! Return options with resolved automatic values.
        const Options &getOptions() const;

        //! Remesh surface with well shaped triangles, smaller in curved areas and larger in flat ones.
        //! Node IDs greater or equal to the number of nodes refer to new nodes (see getNewNodes()).
        std::vector<Triangle> remesh(Statistics &statistics);

        //! Remove triangles with smallest angle below sliverAngle [rad] by flipping
        //! and collapsing edges. No nodes are inserted.
        std::vector<Triangle> fixSlivers(double sliverAngle, Statistics &statistics);

        //! Remove triangles with edge shorter than edgeLength or with area smaller than elementArea.
        std::vector<Triangle> coarsen(double edgeLength, double elementArea, Statistics &statistics);

        //! Return existing nodes which were moved - node IDs and new positions.
        const std::vector<std::pair<uint,RNode>> &getMovedNodes() const;

        //! Return new nodes created by last operation.
        const std::vector<RNode> &getNewNodes() const;

    protected:

        //! Run operation and repeat it with frozen triangles until result is valid.
        std::vector<Triangle> run(Statistics &statistics);

        //! Initialize working mesh from input triangles which are not frozen.
        void initialize(const std::vector<bool> &frozenTriangles);
        void findFeatures();
        void findSizes();
        //! Find target edge length at point of the original surface from curvature around it.
        double findSize(const Vec &p) const;

        void remeshMesh(Statistics &statistics);
        void fixSliversMesh(Statistics &statistics);
        void coarsenMesh(Statistics &statistics);

        uint splitLongEdges();
        uint collapseShortEdges();
        uint removeThinTriangles(double angle);
        uint flipEdges();
        void smoothVertices();
        void gradeSizes();

        void splitEdge(int a, int b);
        //! Collapse vertex a to vertex b. Nothing is changed and false is returned if it is not possible.
        bool collapseEdge(int a, int b, double lengthLimit, bool improveAngle);
        //! Collapse edge in direction which preserves features better.
        bool collapseAny(int a, int b, double lengthLimit, bool improveAngle);
        bool flipEdge(int a, int b);

        //! Distribute original nodes represented by given triangles to the closest of new ones.
        //! Return false if any of them is further than maximum deviation.
        bool distributeNodes(const std::vector<int> &oldTris, const std::vector<std::array<Vec,3>> &newTriangles,
                             std::vector<std::vector<Vec>> &newTriNodes) const;

        //! Check if triangle / feature line is within maximum deviation of the original one.
        bool isClose(const std::array<Vec,3> &triangle, uint surfaceID) const;
        bool isLineClose(const Vec &a, const Vec &b) const;

        bool isSmall(int t) const;
        double findMinAngle(int v0, int v1, int v2) const;
        double findEdgeLength(int a, int b) const;
        Vec findNormal(int v0, int v1, int v2) const;
        std::vector<std::pair<int,int>> findEdges() const;
        void findEdgeTris(int a, int b, std::vector<int> &edgeTris) const;
        void findNeighbors(int v, std::vector<int> &neighbors) const;
        void findFeatureNeighbors(int v, std::vector<int> &neighbors) const;
        bool isFeature(int a, int b) const;
        static uint64_t edgeKey(int a, int b);

};

#endif // RML_SURFACE_REMESHER_H
