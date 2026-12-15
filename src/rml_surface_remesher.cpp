#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <unordered_map>

#include <QScopeGuard>

#include <rbl_error.h>
#include <rbl_logger.h>
#include <rbl_progress.h>
#include <rbl_utils.h>

#include "rml_intersection_search.h"
#include "rml_surface_remesher.h"

typedef RSurfaceRemesher::Vec Vec;

namespace
{

//! Edges are split (collapsed) if they are longer (shorter) than this multiple of target edge length.
constexpr double SplitRatio = 1.4;
constexpr double CollapseRatio = 0.7;
//! Growth of target edge length with distance.
constexpr double SizeGradation = 0.3;
//! Triangles with smaller angle [rad] have unreliable normals.
constexpr double ThinAngle = 0.02;
//! Remeshing finishes with removal of triangles with smaller angle [rad].
constexpr double CleanupAngle = 0.26;
//! Moves of vertices smaller than this multiple of target edge length are ignored.
constexpr double MinMove = 0.02;
//! Maximum number of runs with frozen triangles.
constexpr uint MaxRuns = 20;

inline Vec sub(const Vec &a, const Vec &b)
{
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

inline Vec combine(const Vec &a, double s, const Vec &b)
{
    return {a[0] + s * b[0], a[1] + s * b[1], a[2] + s * b[2]};
}

inline Vec middle(const Vec &a, const Vec &b)
{
    return {0.5 * (a[0] + b[0]), 0.5 * (a[1] + b[1]), 0.5 * (a[2] + b[2])};
}

inline double dot(const Vec &a, const Vec &b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

inline Vec cross(const Vec &a, const Vec &b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

inline double norm(const Vec &a)
{
    return std::sqrt(dot(a,a));
}

inline Vec normalized(const Vec &a)
{
    const double l = norm(a);
    return (l > 0.0) ? Vec{a[0] / l, a[1] / l, a[2] / l} : Vec{0.0, 0.0, 0.0};
}

inline Vec closestOnSegment(const Vec &p, const Vec &a, const Vec &b)
{
    const Vec d = sub(b,a);
    const double l2 = dot(d,d);
    return (l2 > 0.0) ? combine(a,std::clamp(dot(sub(p,a),d) / l2,0.0,1.0),d) : a;
}

//! Closest point of triangle. Segment is a triangle with the last two points equal.
Vec closestOnTriangle(const Vec &p, const std::array<Vec,3> &t)
{
    // Voronoi regions of vertices, edges and interior.
    const Vec ab = sub(t[1],t[0]);
    const Vec ac = sub(t[2],t[0]);
    const Vec ap = sub(p,t[0]);
    const double d1 = dot(ab,ap);
    const double d2 = dot(ac,ap);
    if (d1 <= 0.0 && d2 <= 0.0)
    {
        return t[0];
    }
    const Vec bp = sub(p,t[1]);
    const double d3 = dot(ab,bp);
    const double d4 = dot(ac,bp);
    if (d3 >= 0.0 && d4 <= d3)
    {
        return t[1];
    }
    const double vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0 && d1 > d3)
    {
        return combine(t[0],d1 / (d1 - d3),ab);
    }
    const Vec cp = sub(p,t[2]);
    const double d5 = dot(ab,cp);
    const double d6 = dot(ac,cp);
    if (d6 >= 0.0 && d5 <= d6)
    {
        return t[2];
    }
    const double vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0 && d2 > d6)
    {
        return combine(t[0],d2 / (d2 - d6),ac);
    }
    const double va = d3 * d6 - d5 * d4;
    if (va <= 0.0 && d4 >= d3 && d5 >= d6 && (d4 - d3) + (d5 - d6) > 0.0)
    {
        return combine(t[1],(d4 - d3) / ((d4 - d3) + (d5 - d6)),sub(t[2],t[1]));
    }
    const double sum = va + vb + vc;
    if (va > 0.0 && vb > 0.0 && vc > 0.0)
    {
        return combine(combine(t[0],vb / sum,ab),vc / sum,ac);
    }
    // Degenerate triangle.
    Vec closest = t[0];
    double closestDistance = std::numeric_limits<double>::max();
    for (uint i=0;i<3;i++)
    {
        const Vec q = closestOnSegment(p,t[i],t[(i+1)%3]);
        const Vec d = sub(q,p);
        if (dot(d,d) < closestDistance)
        {
            closestDistance = dot(d,d);
            closest = q;
        }
    }
    return closest;
}

inline double distanceToTriangle(const Vec &p, const std::array<Vec,3> &t)
{
    return norm(sub(closestOnTriangle(p,t),p));
}

double findTriangleMinAngle(const Vec &a, const Vec &b, const Vec &c)
{
    const Vec *p[3] = {&a,&b,&c};
    double minAngle = RConstants::pi;
    for (uint i=0;i<3;i++)
    {
        const Vec e1 = sub(*p[(i+1)%3],*p[i]);
        const Vec e2 = sub(*p[(i+2)%3],*p[i]);
        minAngle = std::min(minAngle,std::atan2(norm(cross(e1,e2)),dot(e1,e2)));
    }
    return minAngle;
}

} // namespace


class RSurfaceRemesher::Tree
{

    protected:

        struct Box
        {
            Vec lower;
            Vec upper;
            //! Children or (leaf) range of items.
            int left, right;
            bool leaf;
        };

        const std::vector<std::array<Vec,3>> &items;
        std::vector<int> order;
        std::vector<Box> boxes;

        int build(int first, int last)
        {
            Box box;
            box.lower.fill(std::numeric_limits<double>::max());
            box.upper.fill(std::numeric_limits<double>::lowest());
            for (int i=first;i<last;i++)
            {
                for (const Vec &p : this->items[this->order[i]])
                {
                    for (uint k=0;k<3;k++)
                    {
                        box.lower[k] = std::min(box.lower[k],p[k]);
                        box.upper[k] = std::max(box.upper[k],p[k]);
                    }
                }
            }
            box.left = first;
            box.right = last;
            box.leaf = (last - first <= 4);
            const int id = int(this->boxes.size());
            this->boxes.push_back(box);
            if (!box.leaf)
            {
                uint axis = 0;
                for (uint k=1;k<3;k++)
                {
                    if (box.upper[k] - box.lower[k] > box.upper[axis] - box.lower[axis])
                    {
                        axis = k;
                    }
                }
                const int half = (first + last) / 2;
                std::nth_element(this->order.begin()+first,this->order.begin()+half,this->order.begin()+last,[&](int a, int b)
                {
                    const double ca = this->items[a][0][axis] + this->items[a][1][axis] + this->items[a][2][axis];
                    const double cb = this->items[b][0][axis] + this->items[b][1][axis] + this->items[b][2][axis];
                    return (ca != cb) ? (ca < cb) : (a < b);
                });
                const int left = this->build(first,half);
                const int right = this->build(half,last);
                this->boxes[id].left = left;
                this->boxes[id].right = right;
            }
            return id;
        }

        double boxDistance(int id, const Vec &p) const
        {
            Vec d;
            for (uint k=0;k<3;k++)
            {
                d[k] = std::max({this->boxes[id].lower[k] - p[k],p[k] - this->boxes[id].upper[k],0.0});
            }
            return norm(d);
        }

        template<typename Accept>
        void findClosest(int id, const Vec &p, const Accept &accept, int &item, double &distance) const
        {
            const Box &box = this->boxes[id];
            if (box.leaf)
            {
                for (int i=box.left;i<box.right;i++)
                {
                    const int candidate = this->order[i];
                    if (!accept(candidate))
                    {
                        continue;
                    }
                    const double d = distanceToTriangle(p,this->items[candidate]);
                    if (d < distance)
                    {
                        distance = d;
                        item = candidate;
                    }
                }
                return;
            }
            const double dl = this->boxDistance(box.left,p);
            const double dr = this->boxDistance(box.right,p);
            const int first = (dl <= dr) ? box.left : box.right;
            const int second = (dl <= dr) ? box.right : box.left;
            if (std::min(dl,dr) < distance)
            {
                this->findClosest(first,p,accept,item,distance);
            }
            if (std::max(dl,dr) < distance)
            {
                this->findClosest(second,p,accept,item,distance);
            }
        }

    public:

        explicit Tree(const std::vector<std::array<Vec,3>> &items)
            : items(items)
        {
            this->order.resize(items.size());
            for (size_t i=0;i<items.size();i++)
            {
                this->order[i] = int(i);
            }
            if (!items.empty())
            {
                this->build(0,int(items.size()));
            }
        }

        //! Find closest accepted item not further than maxDistance. Return -1 if there is none.
        template<typename Accept>
        int findClosest(const Vec &p, double maxDistance, const Accept &accept) const
        {
            int item = -1;
            if (!this->boxes.empty() && this->boxDistance(0,p) < maxDistance)
            {
                this->findClosest(0,p,accept,item,maxDistance);
            }
            return item;
        }

        //! Find items which may be within distance of the sphere (bounding boxes are tested only).
        void findNear(const Vec &p, double distance, std::vector<int> &found) const
        {
            found.clear();
            if (this->boxes.empty())
            {
                return;
            }
            std::vector<int> stack = {0};
            while (!stack.empty())
            {
                const int id = stack.back();
                stack.pop_back();
                if (this->boxDistance(id,p) > distance)
                {
                    continue;
                }
                const Box &box = this->boxes[id];
                if (box.leaf)
                {
                    found.insert(found.end(),this->order.begin()+box.left,this->order.begin()+box.right);
                }
                else
                {
                    stack.push_back(box.left);
                    stack.push_back(box.right);
                }
            }
        }

};

namespace
{

//! Check if triangle is covered by neighborhoods of items.
//! Neighborhood of a convex item is convex, so a triangle with all vertices within the same
//! neighborhood lies in it completely. Otherwise the triangle is subdivided until its size
//! is smaller than the remaining distance.
bool isCovered(const std::array<Vec,3> &t, const std::vector<std::array<Vec,3>> &items, const std::vector<int> &candidates, double distance)
{
    uint longest = 0;
    double longestLength = -1.0;
    for (uint k=0;k<3;k++)
    {
        const double l = norm(sub(t[(k+1)%3],t[k]));
        if (l > longestLength)
        {
            longestLength = l;
            longest = k;
        }
    }
    // Every point of a triangle is closer than this to one of its vertices.
    const double radius = longestLength / std::sqrt(3.0);

    std::vector<int> near;
    near.reserve(candidates.size());
    double reach[3] = {std::numeric_limits<double>::max(),std::numeric_limits<double>::max(),std::numeric_limits<double>::max()};
    for (int item : candidates)
    {
        double itemMax = 0.0;
        double itemMin = std::numeric_limits<double>::max();
        for (uint k=0;k<3;k++)
        {
            const double d = distanceToTriangle(t[k],items[item]);
            reach[k] = std::min(reach[k],d);
            itemMax = std::max(itemMax,d);
            itemMin = std::min(itemMin,d);
        }
        if (itemMax <= distance)
        {
            return true;
        }
        if (itemMin <= distance + radius)
        {
            near.push_back(item);
        }
    }
    const double maxReach = std::max({reach[0],reach[1],reach[2]});
    if (maxReach > distance)
    {
        return false;
    }
    // Distance from the surface grows at most by the distance from the vertex.
    if (maxReach + radius <= distance)
    {
        return true;
    }
    if (radius <= 0.02 * distance)
    {
        return false;
    }
    // Split the longest edge - works for thin triangles and segments as well.
    const Vec &a = t[longest];
    const Vec &b = t[(longest+1)%3];
    const Vec &c = t[(longest+2)%3];
    const Vec m = middle(a,b);
    return isCovered({a,m,c},items,near,distance) && isCovered({m,b,c},items,near,distance);
}

} // namespace


RSurfaceRemesher::Options::Options()
    : minEdgeLength(0.0)
    , maxEdgeLength(0.0)
    , maxDeviation(0.0)
    , featureAngle(R_DEG_TO_RAD(DefaultFeatureAngle))
    , nIterations(5)
{
}


void RSurfaceRemesher::Options::resolve(double diagonal)
{
    if (diagonal <= 0.0)
    {
        diagonal = 1.0;
    }
    if (this->maxEdgeLength <= 0.0)
    {
        this->maxEdgeLength = std::max(DefaultMaxEdgeLengthRatio * diagonal,this->minEdgeLength);
    }
    if (this->minEdgeLength <= 0.0)
    {
        this->minEdgeLength = std::min(DefaultMinEdgeLengthRatio * diagonal,this->maxEdgeLength);
    }
    this->minEdgeLength = std::min(this->minEdgeLength,this->maxEdgeLength);
    if (this->maxDeviation <= 0.0)
    {
        this->maxDeviation = DefaultMaxDeviationRatio * diagonal;
    }
    this->featureAngle = std::clamp(this->featureAngle,0.0,RConstants::pi);
}


RSurfaceRemesher::RSurfaceRemesher(const std::vector<RNode> &nodes,
                                   const std::vector<Triangle> &triangles,
                                   const std::vector<bool> &lockedNodes,
                                   const std::vector<std::pair<uint,uint>> &lockedEdges,
                                   const Options &options)
    : nodes(nodes)
    , inputTriangles(triangles)
    , inputLockedNodes(lockedNodes)
    , inputLockedEdges(lockedEdges)
    , options(options)
    , operation(Operation::Remesh)
    , sliverAngle(0.0)
    , smallLength(0.0)
    , smallArea(0.0)
    , softFeatures(false)
{
    Vec lower = {0.0,0.0,0.0};
    Vec upper = {0.0,0.0,0.0};
    bool first = true;
    for (const Triangle &triangle : triangles)
    {
        for (uint nodeID : triangle.nodes)
        {
            if (nodeID >= nodes.size())
            {
                throw RError(RError::Type::InvalidInput,R_ERROR_REF,"Triangle node ID %u is out of range (%u nodes).",nodeID,uint(nodes.size()));
            }
            const Vec p = {nodes[nodeID].getX(),nodes[nodeID].getY(),nodes[nodeID].getZ()};
            for (uint k=0;k<3;k++)
            {
                lower[k] = first ? p[k] : std::min(lower[k],p[k]);
                upper[k] = first ? p[k] : std::max(upper[k],p[k]);
            }
            first = false;
        }
    }
    this->options.resolve(norm(sub(upper,lower)));

    // Original geometry.
    for (const Triangle &triangle : triangles)
    {
        std::array<Vec,3> t;
        for (uint k=0;k<3;k++)
        {
            const RNode &node = nodes[triangle.nodes[k]];
            t[k] = {node.getX(),node.getY(),node.getZ()};
        }
        this->originalTriangles.push_back(t);
        this->originalNormals.push_back(normalized(cross(sub(t[1],t[0]),sub(t[2],t[0]))));
        this->originalSurfaceIDs.push_back(triangle.surfaceID);
    }
    this->triangleTree = std::make_shared<Tree>(this->originalTriangles);
}


const RSurfaceRemesher::Options &RSurfaceRemesher::getOptions() const
{
    return this->options;
}


const std::vector<std::pair<uint,RNode>> &RSurfaceRemesher::getMovedNodes() const
{
    return this->movedNodes;
}


const std::vector<RNode> &RSurfaceRemesher::getNewNodes() const
{
    return this->newNodes;
}


std::vector<RSurfaceRemesher::Triangle> RSurfaceRemesher::remesh(Statistics &statistics)
{
    this->operation = Operation::Remesh;
    this->softFeatures = false;
    return this->run(statistics);
}


std::vector<RSurfaceRemesher::Triangle> RSurfaceRemesher::fixSlivers(double sliverAngle, Statistics &statistics)
{
    this->operation = Operation::FixSlivers;
    this->sliverAngle = sliverAngle;
    this->softFeatures = false;
    return this->run(statistics);
}


std::vector<RSurfaceRemesher::Triangle> RSurfaceRemesher::coarsen(double edgeLength, double elementArea, Statistics &statistics)
{
    this->operation = Operation::Coarsen;
    this->smallLength = edgeLength;
    this->smallArea = elementArea;
    this->softFeatures = true;
    return this->run(statistics);
}


std::vector<RSurfaceRemesher::Triangle> RSurfaceRemesher::run(Statistics &statistics)
{
    const uint nInput = uint(this->inputTriangles.size());
    const double maxDeviation = this->options.maxDeviation;

    RLogger::info("Maximum deviation:   %g\n",maxDeviation);
    RLogger::info("Feature angle:       %g deg\n",R_RAD_TO_DEG(this->options.featureAngle));
    if (this->operation == Operation::Remesh)
    {
        RLogger::info("Minimum edge length: %g\n",this->options.minEdgeLength);
        RLogger::info("Maximum edge length: %g\n",this->options.maxEdgeLength);
    }

    RProgressInitialize("Remeshing surface",true);
    const auto progressGuard = qScopeGuard([]() { RProgressFinalize(); });

    auto triangleKey = [](const Triangle &triangle) -> std::array<uint,3>
    {
        std::array<uint,3> key = triangle.nodes;
        std::sort(key.begin(),key.end());
        return key;
    };

    std::vector<Vec> inputCenters(nInput);
    std::vector<double> inputRadii(nInput);
    for (uint i=0;i<nInput;i++)
    {
        const std::array<Vec,3> &t = this->originalTriangles[i];
        inputCenters[i] = {(t[0][0] + t[1][0] + t[2][0]) / 3.0,(t[0][1] + t[1][1] + t[2][1]) / 3.0,(t[0][2] + t[1][2] + t[2][2]) / 3.0};
        inputRadii[i] = std::max({norm(sub(t[0],inputCenters[i])),norm(sub(t[1],inputCenters[i])),norm(sub(t[2],inputCenters[i]))});
    }

    std::vector<bool> frozenTriangles(nInput,false);
    for (uint iRun=0;;iRun++)
    {
        statistics = Statistics();
        statistics.maxDeviation = maxDeviation;
        statistics.nInputTriangles = nInput;

        this->initialize(frozenTriangles);
        if (this->operation == Operation::Remesh)
        {
            this->remeshMesh(statistics);
        }
        else if (this->operation == Operation::FixSlivers)
        {
            this->fixSliversMesh(statistics);
        }
        else
        {
            this->coarsenMesh(statistics);
        }

        // Collect nodes and triangles.
        this->movedNodes.clear();
        this->newNodes.clear();
        std::vector<RNode> resultNodes(this->nodes);
        for (size_t v=0;v<this->points.size();v++)
        {
            if (this->vertexTris[v].empty())
            {
                continue;
            }
            const Vec &p = this->points[v];
            const RNode node(p[0],p[1],p[2]);
            uint &nodeID = this->vertexNodeIDs[v];
            if (nodeID == RConstants::eod)
            {
                nodeID = uint(this->nodes.size() + this->newNodes.size());
                this->newNodes.push_back(node);
                resultNodes.push_back(node);
            }
            else
            {
                const RNode &original = this->nodes[nodeID];
                if (original.getX() != p[0] || original.getY() != p[1] || original.getZ() != p[2])
                {
                    this->movedNodes.push_back({nodeID,node});
                    resultNodes[nodeID] = node;
                }
            }
        }
        std::vector<Triangle> triangles;
        for (const Tri &tri : this->tris)
        {
            if (tri.alive)
            {
                triangles.push_back({{this->vertexNodeIDs[tri.v[0]],this->vertexNodeIDs[tri.v[1]],this->vertexNodeIDs[tri.v[2]]},tri.surfaceID});
            }
        }
        for (uint i=0;i<nInput;i++)
        {
            if (frozenTriangles[i])
            {
                triangles.push_back(this->inputTriangles[i]);
                statistics.nFrozenTriangles++;
            }
        }
        statistics.nOutputTriangles = uint(triangles.size());

        // Places where the result is not valid - spheres.
        std::vector<std::pair<Vec,double>> invalid;

        // New self-intersections. Unchanged triangles are not checked, so that
        // intersections already present in the input are left alone.
        std::set<std::array<uint,3>> inputKeys;
        for (const Triangle &triangle : this->inputTriangles)
        {
            inputKeys.insert(triangleKey(triangle));
        }
        std::unordered_set<uint> movedIDs;
        for (const std::pair<uint,RNode> &moved : this->movedNodes)
        {
            movedIDs.insert(moved.first);
        }
        std::vector<RElement> elements(triangles.size(),RElement(R_ELEMENT_TRI1));
        std::vector<uint> elementIDs(triangles.size());
        std::vector<std::array<Vec,3>> resultTriangles(triangles.size());
        for (uint i=0;i<triangles.size();i++)
        {
            for (uint k=0;k<3;k++)
            {
                const RNode &node = resultNodes[triangles[i].nodes[k]];
                elements[i].setNodeId(k,triangles[i].nodes[k]);
                resultTriangles[i][k] = {node.getX(),node.getY(),node.getZ()};
            }
            elementIDs[i] = i;
        }
        const std::vector<unsigned char> intersected = RIntersectionSearch(elements,resultNodes,elementIDs).detect();
        uint nIntersected = 0;
        for (uint i=0;i<triangles.size();i++)
        {
            if (!intersected[i])
            {
                continue;
            }
            bool changed = (inputKeys.find(triangleKey(triangles[i])) == inputKeys.end());
            for (uint k=0;k<3 && !changed;k++)
            {
                changed = (movedIDs.find(triangles[i].nodes[k]) != movedIDs.end());
            }
            if (changed)
            {
                const std::array<Vec,3> &t = resultTriangles[i];
                const Vec center = middle(middle(t[0],t[1]),t[2]);
                invalid.push_back({center,std::max({norm(sub(t[0],center)),norm(sub(t[1],center)),norm(sub(t[2],center))})});
                nIntersected++;
            }
        }

        // Original nodes too far from the new surface (the opposite direction was checked during the operation).
        uint nFar = 0;
        {
            const Tree resultTree(resultTriangles);
            std::vector<Vec> originalPoints;
            std::vector<bool> visited(this->nodes.size(),false);
            for (uint i=0;i<nInput;i++)
            {
                for (uint k=0;k<3;k++)
                {
                    const uint nodeID = this->inputTriangles[i].nodes[k];
                    if (!visited[nodeID])
                    {
                        visited[nodeID] = true;
                        originalPoints.push_back(this->originalTriangles[i][k]);
                    }
                }
            }
            std::vector<unsigned char> isFar(originalPoints.size(),0);
#pragma omp parallel for default(shared)
            for (int64_t i=0;i<int64_t(originalPoints.size());i++)
            {
                isFar[i] = (resultTree.findClosest(originalPoints[i],maxDeviation * (1.0 + 1.0e-9) + std::numeric_limits<double>::min(),[](int) { return true; }) < 0);
            }
            for (size_t i=0;i<originalPoints.size();i++)
            {
                if (isFar[i])
                {
                    invalid.push_back({originalPoints[i],maxDeviation});
                    nFar++;
                }
            }
        }

        if (invalid.empty())
        {
            RLogger::info("Triangles: %u -> %u (split edges: %u, collapsed edges: %u, flipped edges: %u, unchanged triangles: %u)\n",
                          statistics.nInputTriangles,statistics.nOutputTriangles,statistics.nSplitEdges,
                          statistics.nCollapsedEdges,statistics.nFlippedEdges,statistics.nFrozenTriangles);
            return triangles;
        }

        // Freeze input triangles around invalid places, grow the neighborhood if there is nothing more to freeze.
        uint nNewFrozen = 0;
        if (iRun + 1 < MaxRuns)
        {
            double inflation = 0.0;
            while (nNewFrozen == 0 && statistics.nFrozenTriangles < nInput)
            {
                for (uint i=0;i<nInput;i++)
                {
                    for (size_t j=0;j<invalid.size() && !frozenTriangles[i];j++)
                    {
                        const double reach = invalid[j].second + inflation;
                        if (norm(sub(inputCenters[i],invalid[j].first)) > reach + inputRadii[i])
                        {
                            continue;
                        }
                        if (distanceToTriangle(invalid[j].first,this->originalTriangles[i]) <= reach)
                        {
                            frozenTriangles[i] = true;
                            nNewFrozen++;
                        }
                    }
                }
                inflation = (inflation > 0.0) ? 2.0 * inflation : maxDeviation;
            }
        }
        RLogger::info("New intersections: %u triangles, nodes out of maximum deviation: %u, keeping %u more input triangles\n",
                      nIntersected,nFar,nNewFrozen);
        if (nNewFrozen == 0)
        {
            RLogger::warning("Surface could not be changed without violating its shape - it is kept unchanged.\n");
            this->movedNodes.clear();
            this->newNodes.clear();
            statistics = Statistics();
            statistics.maxDeviation = maxDeviation;
            statistics.nInputTriangles = statistics.nOutputTriangles = statistics.nFrozenTriangles = nInput;
            return this->inputTriangles;
        }
    }
}


void RSurfaceRemesher::initialize(const std::vector<bool> &frozenTriangles)
{
    this->points.clear();
    this->vertexNodeIDs.clear();
    this->corners.clear();
    this->sizes.clear();
    this->tris.clear();
    this->triOriginals.clear();
    this->vertexTris.clear();
    this->triNodes.clear();
    this->lockedEdges.clear();
    this->features.clear();

    std::vector<int> nodeVertex(this->nodes.size(),-1);
    std::set<std::array<uint,4>> keys;
    for (size_t i=0;i<this->inputTriangles.size();i++)
    {
        const Triangle &triangle = this->inputTriangles[i];
        const std::array<uint,3> &n = triangle.nodes;
        if (frozenTriangles[i] || n[0] == n[1] || n[1] == n[2] || n[2] == n[0])
        {
            continue;
        }
        // Exact duplicates within the same surface are dropped.
        std::array<uint,4> key = {n[0],n[1],n[2],triangle.surfaceID};
        std::sort(key.begin(),key.begin()+3);
        if (!keys.insert(key).second)
        {
            continue;
        }
        Tri tri;
        tri.surfaceID = triangle.surfaceID;
        tri.alive = true;
        std::vector<Vec> nodes;
        for (uint k=0;k<3;k++)
        {
            int &v = nodeVertex[n[k]];
            if (v < 0)
            {
                v = int(this->points.size());
                nodes.push_back(this->originalTriangles[i][k]);
                this->points.push_back(this->originalTriangles[i][k]);
                this->vertexNodeIDs.push_back(n[k]);
                this->corners.push_back(n[k] < this->inputLockedNodes.size() && this->inputLockedNodes[n[k]]);
                this->vertexTris.push_back({});
            }
            tri.v[k] = v;
            this->vertexTris[v].push_back(int(this->tris.size()));
        }
        this->tris.push_back(tri);
        this->triOriginals.push_back(int(i));
        this->triNodes.push_back(nodes);
    }

    // Nodes and edges of frozen triangles are locked.
    auto lockEdge = [&](uint n1, uint n2)
    {
        if (n1 < nodeVertex.size() && n2 < nodeVertex.size() && nodeVertex[n1] >= 0 && nodeVertex[n2] >= 0 && n1 != n2)
        {
            this->lockedEdges.insert(RSurfaceRemesher::edgeKey(nodeVertex[n1],nodeVertex[n2]));
        }
    };
    for (size_t i=0;i<this->inputTriangles.size();i++)
    {
        if (!frozenTriangles[i])
        {
            continue;
        }
        const std::array<uint,3> &n = this->inputTriangles[i].nodes;
        for (uint k=0;k<3;k++)
        {
            if (nodeVertex[n[k]] >= 0)
            {
                this->corners[nodeVertex[n[k]]] = 1;
            }
            lockEdge(n[k],n[(k+1)%3]);
        }
    }
    for (const std::pair<uint,uint> &edge : this->inputLockedEdges)
    {
        lockEdge(edge.first,edge.second);
    }

    this->findFeatures();
    this->findSizes();
}


void RSurfaceRemesher::findFeatures()
{
    const double cosFeature = std::cos(this->options.featureAngle);
    this->originalLines.clear();

    std::vector<int> edgeTris;
    for (const std::pair<int,int> &edge : this->findEdges())
    {
        const int a = edge.first;
        const int b = edge.second;
        this->findEdgeTris(a,b,edgeTris);

        // Non-manifold and inconsistently oriented edges - their vertices are never moved.
        bool isRegular = (edgeTris.size() <= 2);
        bool isFeature = (edgeTris.size() != 2);
        if (edgeTris.size() == 2)
        {
            const Tri &t1 = this->tris[edgeTris[0]];
            const Tri &t2 = this->tris[edgeTris[1]];
            bool forward[2] = {false,false};
            for (uint k=0;k<3;k++)
            {
                forward[0] = forward[0] || (t1.v[k] == a && t1.v[(k+1)%3] == b);
                forward[1] = forward[1] || (t2.v[k] == a && t2.v[(k+1)%3] == b);
            }
            isRegular = (forward[0] != forward[1]);
            isFeature = !isRegular || (t1.surfaceID != t2.surfaceID);
            if (!isFeature && !this->softFeatures)
            {
                const Vec n1 = normalized(this->findNormal(t1.v[0],t1.v[1],t1.v[2]));
                const Vec n2 = normalized(this->findNormal(t2.v[0],t2.v[1],t2.v[2]));
                isFeature = (dot(n1,n1) > 0.0 && dot(n2,n2) > 0.0 && dot(n1,n2) < cosFeature);
            }
        }
        const uint64_t key = RSurfaceRemesher::edgeKey(a,b);
        const bool isLocked = (this->lockedEdges.find(key) != this->lockedEdges.end());
        if (!isRegular || isLocked)
        {
            this->corners[a] = this->corners[b] = 1;
        }
        if (isFeature || isLocked)
        {
            this->features.insert(key);
            this->originalLines.push_back({this->points[a],this->points[b],this->points[b]});
        }
    }
    this->lineTree = std::make_shared<Tree>(this->originalLines);

    // Ends, junctions and sharp turns of feature lines.
    std::vector<int> neighbors;
    for (size_t v=0;v<this->points.size();v++)
    {
        this->findFeatureNeighbors(int(v),neighbors);
        if (neighbors.empty())
        {
            continue;
        }
        if (neighbors.size() != 2)
        {
            this->corners[v] = 1;
            continue;
        }
        const Vec d1 = normalized(sub(this->points[v],this->points[neighbors[0]]));
        const Vec d2 = normalized(sub(this->points[neighbors[1]],this->points[v]));
        if (dot(d1,d2) < std::cos(R_DEG_TO_RAD(40.0)))
        {
            this->corners[v] = 1;
        }
    }
}


void RSurfaceRemesher::findSizes()
{
    const double maxLength = this->options.maxEdgeLength;
    const double minLength = this->options.minEdgeLength;

    this->sizes.assign(this->points.size(),maxLength);
    this->originalSizes.assign(this->originalTriangles.size(),{maxLength,maxLength,maxLength});
    if (this->operation != Operation::Remesh)
    {
        return;
    }

    std::vector<int> edgeTris;
    for (const std::pair<int,int> &edge : this->findEdges())
    {
        const int a = edge.first;
        const int b = edge.second;
        const double length = this->findEdgeLength(a,b);

        // Edge between two fixed vertices stays - elements around should not be much larger.
        if (this->corners[a] && this->corners[b] && this->isFeature(a,b))
        {
            this->sizes[a] = std::min(this->sizes[a],length);
            this->sizes[b] = std::min(this->sizes[b],length);
        }
        this->findEdgeTris(a,b,edgeTris);
        if (edgeTris.size() != 2 || this->isFeature(a,b) || length <= 0.0)
        {
            continue;
        }

        // Radius of curvature from angle between normals and distance between centers of triangles.
        const std::array<int,3> &v1 = this->tris[edgeTris[0]].v;
        const std::array<int,3> &v2 = this->tris[edgeTris[1]].v;
        const Vec n1 = this->findNormal(v1[0],v1[1],v1[2]);
        const Vec n2 = this->findNormal(v2[0],v2[1],v2[2]);
        const double height1 = norm(n1) / length;
        const double height2 = norm(n2) / length;
        const double angle = std::atan2(norm(cross(n1,n2)),dot(n1,n2));
        if (angle < ThinAngle || height1 <= 0.0 || height2 <= 0.0)
        {
            continue;
        }
        const double radius = std::min(0.5 * (height1 + height2),2.0 * std::min(height1,height2)) / angle;
        // Length of chord with height equal to a half of maximum deviation.
        const double size = std::clamp(2.0 * std::sqrt(radius * this->options.maxDeviation),minLength,maxLength);
        for (int t : edgeTris)
        {
            const std::array<int,3> &v = this->tris[t].v;
            for (uint k=0;k<3;k++)
            {
                const bool isOnEdge = (v[k] == a || v[k] == b);
                const double distance = isOnEdge ? 0.0 : distanceToTriangle(this->points[v[k]],{this->points[a],this->points[b],this->points[b]});
                this->sizes[v[k]] = std::min(this->sizes[v[k]],size + SizeGradation * distance);
                if (isOnEdge && (v[(k+1)%3] == a || v[(k+1)%3] == b))
                {
                    this->originalSizes[this->triOriginals[t]][k] = size;
                }
            }
        }
    }
}


double RSurfaceRemesher::findSize(const Vec &p) const
{
    double size = this->options.maxEdgeLength;
    const int t = this->triangleTree->findClosest(p,std::numeric_limits<double>::max(),[](int) { return true; });
    for (uint k=0;t>=0 && k<3;k++)
    {
        if (this->originalSizes[t][k] < size)
        {
            const Vec &a = this->originalTriangles[t][k];
            const Vec &b = this->originalTriangles[t][(k+1)%3];
            size = std::min(size,this->originalSizes[t][k] + SizeGradation * distanceToTriangle(p,{a,b,b}));
        }
    }
    return size;
}


void RSurfaceRemesher::gradeSizes()
{
    for (uint i=0;i<50;i++)
    {
        bool changed = false;
        for (const Tri &tri : this->tris)
        {
            if (!tri.alive)
            {
                continue;
            }
            for (uint k=0;k<3;k++)
            {
                int a = tri.v[k];
                int b = tri.v[(k+1)%3];
                const double growth = SizeGradation * this->findEdgeLength(a,b);
                if (this->sizes[a] < this->sizes[b])
                {
                    std::swap(a,b);
                }
                if (this->sizes[a] > (this->sizes[b] + growth) * (1.0 + 1.0e-6))
                {
                    this->sizes[a] = this->sizes[b] + growth;
                    changed = true;
                }
            }
        }
        if (!changed)
        {
            break;
        }
    }
}


void RSurfaceRemesher::remeshMesh(Statistics &statistics)
{
    this->gradeSizes();
    for (uint i=0;i<this->options.nIterations;i++)
    {
        RProgressPrint(i+1,this->options.nIterations);
        for (uint j=0;j<15;j++)
        {
            const uint nSplit = this->splitLongEdges();
            if (nSplit == 0)
            {
                break;
            }
            statistics.nSplitEdges += nSplit;
            statistics.nFlippedEdges += this->flipEdges();
            this->gradeSizes();
        }
        statistics.nCollapsedEdges += this->collapseShortEdges();
        statistics.nFlippedEdges += this->flipEdges();
        this->smoothVertices();
        statistics.nFlippedEdges += this->flipEdges();
    }
    for (uint i=0;i<5;i++)
    {
        const uint nRemoved = this->removeThinTriangles(CleanupAngle);
        statistics.nCollapsedEdges += nRemoved;
        statistics.nFlippedEdges += this->flipEdges();
        this->smoothVertices();
        if (nRemoved == 0)
        {
            break;
        }
    }
    statistics.nFlippedEdges += this->flipEdges();
}


void RSurfaceRemesher::fixSliversMesh(Statistics &statistics)
{
    for (uint i=0;i<20;i++)
    {
        RProgressPrint(i+1,20);
        uint nChanged = 0;
        // Edges of slivers are flipped only, so that the rest of the mesh stays unchanged.
        for (size_t t=0;t<this->tris.size();t++)
        {
            const std::array<int,3> v = this->tris[t].v;
            if (!this->tris[t].alive || this->findMinAngle(v[0],v[1],v[2]) >= this->sliverAngle)
            {
                continue;
            }
            for (uint k=0;k<3;k++)
            {
                if (this->flipEdge(v[k],v[(k+1)%3]))
                {
                    statistics.nFlippedEdges++;
                    nChanged++;
                    break;
                }
            }
        }
        const uint nRemoved = this->removeThinTriangles(this->sliverAngle);
        statistics.nCollapsedEdges += nRemoved;
        if (nChanged + nRemoved == 0)
        {
            break;
        }
    }
    for (const Tri &tri : this->tris)
    {
        if (tri.alive && this->findMinAngle(tri.v[0],tri.v[1],tri.v[2]) < this->sliverAngle)
        {
            statistics.nRemaining++;
        }
    }
}


void RSurfaceRemesher::coarsenMesh(Statistics &statistics)
{
    const double unlimited = std::numeric_limits<double>::max();
    for (uint i=0;i<100;i++)
    {
        RProgressPrint(1.0);
        std::vector<std::pair<double,int>> small;
        for (size_t t=0;t<this->tris.size();t++)
        {
            if (this->tris[t].alive && this->isSmall(int(t)))
            {
                const std::array<int,3> &v = this->tris[t].v;
                small.push_back({norm(this->findNormal(v[0],v[1],v[2])),int(t)});
            }
        }
        std::sort(small.begin(),small.end());
        uint nCollapsed = 0;
        for (const std::pair<double,int> &item : small)
        {
            const Tri tri = this->tris[item.second];
            if (!tri.alive || !this->isSmall(item.second))
            {
                continue;
            }
            std::array<std::pair<double,uint>,3> edges;
            for (uint k=0;k<3;k++)
            {
                edges[k] = {this->findEdgeLength(tri.v[k],tri.v[(k+1)%3]),k};
            }
            std::sort(edges.begin(),edges.end());
            for (const std::pair<double,uint> &edge : edges)
            {
                // Longer edges are collapsed only to get rid of small area.
                if (edge.first >= this->smallLength && edge.second != edges[0].second)
                {
                    break;
                }
                if (this->collapseAny(tri.v[edge.second],tri.v[(edge.second+1)%3],unlimited,false))
                {
                    nCollapsed++;
                    break;
                }
            }
        }
        statistics.nCollapsedEdges += nCollapsed;
        if (nCollapsed == 0)
        {
            break;
        }
        statistics.nFlippedEdges += this->flipEdges();
    }
    for (size_t t=0;t<this->tris.size();t++)
    {
        if (this->tris[t].alive && this->isSmall(int(t)))
        {
            statistics.nRemaining++;
        }
    }
}


uint RSurfaceRemesher::splitLongEdges()
{
    std::vector<std::pair<double,std::pair<int,int>>> longEdges;
    for (const std::pair<int,int> &edge : this->findEdges())
    {
        const double length = this->findEdgeLength(edge.first,edge.second);
        if (length > SplitRatio * std::min(this->sizes[edge.first],this->sizes[edge.second]) &&
            this->lockedEdges.find(RSurfaceRemesher::edgeKey(edge.first,edge.second)) == this->lockedEdges.end())
        {
            longEdges.push_back({-length,edge});
        }
    }
    std::sort(longEdges.begin(),longEdges.end());
    for (const std::pair<double,std::pair<int,int>> &edge : longEdges)
    {
        this->splitEdge(edge.second.first,edge.second.second);
    }
    return uint(longEdges.size());
}


uint RSurfaceRemesher::collapseShortEdges()
{
    uint nCollapsed = 0;
    std::vector<int> edgeTris;
    for (uint i=0;i<5;i++)
    {
        std::vector<std::pair<double,std::pair<int,int>>> shortEdges;
        for (const std::pair<int,int> &edge : this->findEdges())
        {
            const double length = this->findEdgeLength(edge.first,edge.second);
            if (length < CollapseRatio * std::min(this->sizes[edge.first],this->sizes[edge.second]))
            {
                shortEdges.push_back({length,edge});
            }
        }
        std::sort(shortEdges.begin(),shortEdges.end());
        uint nPass = 0;
        for (const std::pair<double,std::pair<int,int>> &edge : shortEdges)
        {
            const int a = edge.second.first;
            const int b = edge.second.second;
            this->findEdgeTris(a,b,edgeTris);
            if (!edgeTris.empty() && this->collapseAny(a,b,SplitRatio * std::max(this->sizes[a],this->sizes[b]),false))
            {
                nPass++;
            }
        }
        nCollapsed += nPass;
        if (nPass == 0)
        {
            break;
        }
    }
    return nCollapsed;
}


uint RSurfaceRemesher::removeThinTriangles(double angle)
{
    uint nRemoved = 0;
    for (size_t t=0;t<this->tris.size();t++)
    {
        const std::array<int,3> v = this->tris[t].v;
        if (!this->tris[t].alive || this->findMinAngle(v[0],v[1],v[2]) >= angle)
        {
            continue;
        }
        uint shortest = 0;
        for (uint k=1;k<3;k++)
        {
            if (this->findEdgeLength(v[k],v[(k+1)%3]) < this->findEdgeLength(v[shortest],v[(shortest+1)%3]))
            {
                shortest = k;
            }
        }
        if (this->collapseAny(v[shortest],v[(shortest+1)%3],std::numeric_limits<double>::max(),true))
        {
            nRemoved++;
        }
    }
    return nRemoved;
}


uint RSurfaceRemesher::flipEdges()
{
    uint nFlipped = 0;
    for (uint i=0;i<5;i++)
    {
        uint nPass = 0;
        for (const std::pair<int,int> &edge : this->findEdges())
        {
            if (this->flipEdge(edge.first,edge.second))
            {
                nPass++;
            }
        }
        nFlipped += nPass;
        if (nPass == 0)
        {
            break;
        }
    }
    return nFlipped;
}


void RSurfaceRemesher::smoothVertices()
{
    const int64_t nVertices = int64_t(this->points.size());
    std::vector<Vec> newPoints(this->points);

#pragma omp parallel for default(shared) schedule(dynamic,64)
    for (int64_t i=0;i<nVertices;i++)
    {
        const int v = int(i);
        if (this->vertexTris[v].empty() || this->corners[v])
        {
            continue;
        }
        std::vector<int> neighbors;
        this->findFeatureNeighbors(v,neighbors);

        Vec target = {0.0,0.0,0.0};
        double weightSum = 0.0;
        if (!neighbors.empty())
        {
            // Feature line - center of the neighboring edges, moved back to the original line.
            for (int n : neighbors)
            {
                const double weight = this->findEdgeLength(v,n);
                target = combine(target,weight,middle(this->points[v],this->points[n]));
                weightSum += weight;
            }
            if (weightSum <= 0.0)
            {
                continue;
            }
            target = {target[0] / weightSum,target[1] / weightSum,target[2] / weightSum};
            const Vec direction = normalized(sub(this->points[neighbors[1]],this->points[neighbors[0]]));
            const int line = this->lineTree->findClosest(target,std::numeric_limits<double>::max(),[&](int item)
            {
                return (std::abs(dot(normalized(sub(this->originalLines[item][1],this->originalLines[item][0])),direction)) > 0.5);
            });
            if (line >= 0)
            {
                newPoints[v] = closestOnTriangle(target,this->originalLines[line]);
            }
            continue;
        }

        // Center of neighboring triangles weighted by area relative to the target size, moved back to the original surface.
        Vec normal = {0.0,0.0,0.0};
        for (int t : this->vertexTris[v])
        {
            const std::array<int,3> &tv = this->tris[t].v;
            const Vec n = this->findNormal(tv[0],tv[1],tv[2]);
            const double size = this->sizes[tv[0]] + this->sizes[tv[1]] + this->sizes[tv[2]];
            const double weight = norm(n) / (size * size);
            for (int k : tv)
            {
                target = combine(target,weight / 3.0,this->points[k]);
            }
            weightSum += weight;
            normal = combine(normal,1.0,n);
        }
        if (weightSum <= 0.0)
        {
            continue;
        }
        target = {target[0] / weightSum,target[1] / weightSum,target[2] / weightSum};
        normal = normalized(normal);
        const uint surfaceID = this->tris[this->vertexTris[v][0]].surfaceID;
        const int triangle = this->triangleTree->findClosest(target,std::numeric_limits<double>::max(),[&](int item)
        {
            return (this->originalSurfaceIDs[item] == surfaceID && dot(this->originalNormals[item],normal) > 0.3);
        });
        if (triangle >= 0)
        {
            newPoints[v] = closestOnTriangle(target,this->originalTriangles[triangle]);
        }
    }

    // Accept only moves which do not fold or spoil triangles and preserve the shape.
    std::vector<int> neighbors;
    for (int v=0;v<int(nVertices);v++)
    {
        if (norm(sub(newPoints[v],this->points[v])) <= MinMove * this->sizes[v])
        {
            continue;
        }
        const Vec oldPoint = this->points[v];
        double oldAngle = RConstants::pi;
        double newAngle = RConstants::pi;
        std::vector<Vec> oldNormals;
        for (int t : this->vertexTris[v])
        {
            const std::array<int,3> &tv = this->tris[t].v;
            oldNormals.push_back(normalized(this->findNormal(tv[0],tv[1],tv[2])));
            oldAngle = std::min(oldAngle,this->findMinAngle(tv[0],tv[1],tv[2]));
        }
        this->points[v] = newPoints[v];
        bool accept = true;
        for (size_t i=0;i<this->vertexTris[v].size() && accept;i++)
        {
            const std::array<int,3> &tv = this->tris[this->vertexTris[v][i]].v;
            newAngle = std::min(newAngle,this->findMinAngle(tv[0],tv[1],tv[2]));
            accept = (oldAngle < ThinAngle || dot(oldNormals[i],normalized(this->findNormal(tv[0],tv[1],tv[2]))) > 0.7);
        }
        accept = accept && (newAngle >= oldAngle || newAngle > 0.4);
        for (size_t i=0;i<this->vertexTris[v].size() && accept;i++)
        {
            const Tri &tri = this->tris[this->vertexTris[v][i]];
            accept = this->isClose({this->points[tri.v[0]],this->points[tri.v[1]],this->points[tri.v[2]]},tri.surfaceID);
        }
        this->findFeatureNeighbors(v,neighbors);
        for (size_t i=0;i<neighbors.size() && accept;i++)
        {
            accept = this->isLineClose(this->points[v],this->points[neighbors[i]]);
        }
        std::vector<std::vector<Vec>> newTriNodes;
        if (accept)
        {
            std::vector<std::array<Vec,3>> newTriangles;
            for (int t : this->vertexTris[v])
            {
                const std::array<int,3> &tv = this->tris[t].v;
                newTriangles.push_back({this->points[tv[0]],this->points[tv[1]],this->points[tv[2]]});
            }
            accept = this->distributeNodes(this->vertexTris[v],newTriangles,newTriNodes);
        }
        if (!accept)
        {
            this->points[v] = oldPoint;
        }
        else
        {
            for (size_t i=0;i<this->vertexTris[v].size();i++)
            {
                this->triNodes[this->vertexTris[v][i]] = newTriNodes[i];
            }
        }
    }
}


void RSurfaceRemesher::splitEdge(int a, int b)
{
    std::vector<int> edgeTris;
    this->findEdgeTris(a,b,edgeTris);

    const int m = int(this->points.size());
    this->points.push_back(middle(this->points[a],this->points[b]));
    this->vertexNodeIDs.push_back(RConstants::eod);
    this->corners.push_back(edgeTris.size() > 2);
    // Curvature along the edge is not known at its ends - long edges of strips have to find it.
    this->sizes.push_back(std::min(this->findSize(this->points[m]),
                                   std::min(this->sizes[a],this->sizes[b]) + 0.5 * SizeGradation * this->findEdgeLength(a,b)));
    this->vertexTris.push_back({});

    for (int t : edgeTris)
    {
        Tri other = this->tris[t];
        const int o = int(this->tris.size());
        for (int &v : this->tris[t].v)
        {
            if (v == b)
            {
                v = m;
            }
        }
        for (int &v : other.v)
        {
            if (v == a)
            {
                v = m;
            }
            this->vertexTris[v].push_back(o);
        }
        this->tris.push_back(other);
        auto triangleOf = [&](int s) -> std::array<Vec,3>
        {
            const std::array<int,3> &v = this->tris[s].v;
            return {this->points[v[0]],this->points[v[1]],this->points[v[2]]};
        };
        std::vector<std::vector<Vec>> halves;
        this->distributeNodes({t},{triangleOf(t),triangleOf(o)},halves);
        this->triNodes[t] = halves[0];
        this->triNodes.push_back(halves[1]);
        this->vertexTris[m].push_back(t);
        std::vector<int> &bTris = this->vertexTris[b];
        bTris.erase(std::find(bTris.begin(),bTris.end(),t));
    }

    if (this->features.erase(RSurfaceRemesher::edgeKey(a,b)) > 0)
    {
        this->features.insert(RSurfaceRemesher::edgeKey(a,m));
        this->features.insert(RSurfaceRemesher::edgeKey(m,b));
    }
}


bool RSurfaceRemesher::collapseAny(int a, int b, double lengthLimit, bool improveAngle)
{
    // Vertex on a sharper feature is kept.
    auto findSharpness = [&](int v) -> double
    {
        double sharpness = 0.0;
        const std::vector<int> &vt = this->vertexTris[v];
        const std::array<int,3> &v0 = this->tris[vt[0]].v;
        const Vec n0 = normalized(this->findNormal(v0[0],v0[1],v0[2]));
        for (int t : vt)
        {
            const std::array<int,3> &tv = this->tris[t].v;
            sharpness = std::max(sharpness,1.0 - dot(n0,normalized(this->findNormal(tv[0],tv[1],tv[2]))));
        }
        return sharpness;
    };
    if (this->softFeatures && findSharpness(a) > findSharpness(b))
    {
        std::swap(a,b);
    }
    return this->collapseEdge(a,b,lengthLimit,improveAngle) || this->collapseEdge(b,a,lengthLimit,improveAngle);
}


bool RSurfaceRemesher::collapseEdge(int a, int b, double lengthLimit, bool improveAngle)
{
    if (this->corners[a])
    {
        return false;
    }

    std::vector<int> edgeTris;
    this->findEdgeTris(a,b,edgeTris);
    if (edgeTris.empty() || edgeTris.size() > 2)
    {
        return false;
    }

    // Vertex of a feature line may only slide along the line.
    std::vector<int> lineNeighbors;
    this->findFeatureNeighbors(a,lineNeighbors);
    int other = -1;
    if (!lineNeighbors.empty())
    {
        if (lineNeighbors.size() != 2 || !this->isFeature(a,b))
        {
            return false;
        }
        other = (lineNeighbors[0] == b) ? lineNeighbors[1] : lineNeighbors[0];
        if (!this->isLineClose(this->points[other],this->points[b]))
        {
            return false;
        }
    }

    // Link condition - common neighbors are only the opposite vertices of triangles sharing the edge.
    std::vector<int> neighborsA, neighborsB, common;
    this->findNeighbors(a,neighborsA);
    this->findNeighbors(b,neighborsB);
    std::set_intersection(neighborsA.begin(),neighborsA.end(),neighborsB.begin(),neighborsB.end(),std::back_inserter(common));
    if (common.size() != edgeTris.size() || (other >= 0 && std::binary_search(neighborsB.begin(),neighborsB.end(),other)))
    {
        return false;
    }
    // Surface of two coincident triangles must not be created.
    if (this->vertexTris[a].size() <= edgeTris.size() || (neighborsA.size() == 3 && neighborsB.size() == 3))
    {
        return false;
    }
    // New edges must not coincide with locked edges of elements outside of the working mesh.
    for (int n : neighborsA)
    {
        if (n != b && !std::binary_search(neighborsB.begin(),neighborsB.end(),n) &&
            this->lockedEdges.find(RSurfaceRemesher::edgeKey(b,n)) != this->lockedEdges.end())
        {
            return false;
        }
    }

    // Shape of new triangles.
    Vec normalSum = {0.0,0.0,0.0};
    double oldAngle = RConstants::pi;
    double newAngle = RConstants::pi;
    for (int t : this->vertexTris[a])
    {
        const std::array<int,3> &v = this->tris[t].v;
        normalSum = combine(normalSum,1.0,this->findNormal(v[0],v[1],v[2]));
        oldAngle = std::min(oldAngle,this->findMinAngle(v[0],v[1],v[2]));
    }
    normalSum = normalized(normalSum);

    const Vec &pb = this->points[b];
    std::vector<std::pair<std::array<Vec,3>,uint>> newTriangles;
    std::vector<int> changedTris;
    for (int t : this->vertexTris[a])
    {
        if (t == edgeTris[0] || t == edgeTris.back())
        {
            continue;
        }
        const std::array<int,3> &oldV = this->tris[t].v;
        std::array<int,3> newV = oldV;
        std::array<Vec,3> newT;
        for (uint k=0;k<3;k++)
        {
            if (newV[k] == a)
            {
                newV[k] = b;
            }
            else if (norm(sub(this->points[newV[k]],pb)) > lengthLimit)
            {
                return false;
            }
            newT[k] = this->points[newV[k]];
        }
        const Vec oldNormal = normalized(this->findNormal(oldV[0],oldV[1],oldV[2]));
        const Vec newNormal = normalized(this->findNormal(newV[0],newV[1],newV[2]));
        const double angle = findTriangleMinAngle(newT[0],newT[1],newT[2]);
        newAngle = std::min(newAngle,angle);
        // Folded triangles.
        if (this->findMinAngle(oldV[0],oldV[1],oldV[2]) > ThinAngle && dot(oldNormal,newNormal) < (this->softFeatures ? 0.2 : 0.7))
        {
            return false;
        }
        if (lineNeighbors.empty() && !this->softFeatures && dot(normalSum,newNormal) < 0.6)
        {
            return false;
        }
        changedTris.push_back(t);
        newTriangles.push_back({newT,this->tris[t].surfaceID});
    }
    if (improveAngle ? (newAngle <= oldAngle) : (newAngle < std::min(oldAngle,0.17)))
    {
        return false;
    }
    // New surface must stay close to the original one and the other way around.
    std::vector<std::array<Vec,3>> changedTriangles;
    for (const std::pair<std::array<Vec,3>,uint> &triangle : newTriangles)
    {
        changedTriangles.push_back(triangle.first);
    }
    std::vector<std::vector<Vec>> changedNodes;
    if (!this->distributeNodes(this->vertexTris[a],changedTriangles,changedNodes))
    {
        return false;
    }
    for (const std::pair<std::array<Vec,3>,uint> &triangle : newTriangles)
    {
        if (!this->isClose(triangle.first,triangle.second))
        {
            return false;
        }
    }

    for (size_t i=0;i<changedTris.size();i++)
    {
        this->triNodes[changedTris[i]] = changedNodes[i];
    }
    for (int t : edgeTris)
    {
        this->tris[t].alive = false;
        for (int v : this->tris[t].v)
        {
            std::vector<int> &vt = this->vertexTris[v];
            vt.erase(std::find(vt.begin(),vt.end(),t));
        }
    }
    for (int t : this->vertexTris[a])
    {
        for (int &v : this->tris[t].v)
        {
            if (v == a)
            {
                v = b;
            }
        }
        this->vertexTris[b].push_back(t);
    }
    this->vertexTris[a].clear();
    if (other >= 0)
    {
        this->features.erase(RSurfaceRemesher::edgeKey(a,b));
        this->features.erase(RSurfaceRemesher::edgeKey(a,other));
        this->features.insert(RSurfaceRemesher::edgeKey(b,other));
    }
    this->sizes[b] = std::min(this->sizes[a],this->sizes[b]);
    return true;
}


bool RSurfaceRemesher::flipEdge(int a, int b)
{
    if (this->isFeature(a,b))
    {
        return false;
    }
    std::vector<int> edgeTris;
    this->findEdgeTris(a,b,edgeTris);
    if (edgeTris.size() != 2)
    {
        return false;
    }
    // First triangle traverses edge a -> b.
    int t1 = edgeTris[0];
    int t2 = edgeTris[1];
    const std::array<int,3> &v1 = this->tris[t1].v;
    if (!((v1[0] == a && v1[1] == b) || (v1[1] == a && v1[2] == b) || (v1[2] == a && v1[0] == b)))
    {
        std::swap(t1,t2);
    }
    const std::array<int,3> &u1 = this->tris[t1].v;
    const std::array<int,3> &u2 = this->tris[t2].v;
    const int c = u1[0] + u1[1] + u1[2] - a - b;
    const int d = u2[0] + u2[1] + u2[2] - a - b;

    const double oldAngle = std::min(this->findMinAngle(a,b,c),this->findMinAngle(b,a,d));
    const double newAngle = std::min(this->findMinAngle(a,d,c),this->findMinAngle(d,b,c));
    if (c == d || newAngle <= oldAngle * 1.0001)
    {
        return false;
    }
    std::vector<int> neighbors;
    this->findNeighbors(c,neighbors);
    if (std::binary_search(neighbors.begin(),neighbors.end(),d) ||
        this->lockedEdges.find(RSurfaceRemesher::edgeKey(c,d)) != this->lockedEdges.end())
    {
        return false;
    }
    const Vec normal = normalized(combine(this->findNormal(a,b,c),1.0,this->findNormal(b,a,d)));
    if (dot(normalized(this->findNormal(a,d,c)),normal) < 0.8 || dot(normalized(this->findNormal(d,b,c)),normal) < 0.8)
    {
        return false;
    }
    const uint surfaceID = this->tris[t1].surfaceID;
    if (!this->isClose({this->points[a],this->points[d],this->points[c]},surfaceID) ||
        !this->isClose({this->points[d],this->points[b],this->points[c]},surfaceID))
    {
        return false;
    }

    std::vector<std::vector<Vec>> newNodes;
    if (!this->distributeNodes({t1,t2},{std::array<Vec,3>{this->points[a],this->points[d],this->points[c]},
                                        std::array<Vec,3>{this->points[d],this->points[b],this->points[c]}},newNodes))
    {
        return false;
    }
    this->triNodes[t1] = newNodes[0];
    this->triNodes[t2] = newNodes[1];

    std::vector<int> &aTris = this->vertexTris[a];
    std::vector<int> &bTris = this->vertexTris[b];
    aTris.erase(std::find(aTris.begin(),aTris.end(),t2));
    bTris.erase(std::find(bTris.begin(),bTris.end(),t1));
    this->tris[t1].v = {a,d,c};
    this->tris[t2].v = {d,b,c};
    this->vertexTris[d].push_back(t1);
    this->vertexTris[c].push_back(t2);
    return true;
}


bool RSurfaceRemesher::distributeNodes(const std::vector<int> &oldTris, const std::vector<std::array<Vec,3>> &newTriangles,
                                       std::vector<std::vector<Vec>> &newTriNodes) const
{
    bool withinDeviation = true;
    newTriNodes.assign(newTriangles.size(),{});
    for (int t : oldTris)
    {
        for (const Vec &node : this->triNodes[t])
        {
            size_t closest = 0;
            double closestDistance = std::numeric_limits<double>::max();
            for (size_t i=0;i<newTriangles.size();i++)
            {
                const double distance = distanceToTriangle(node,newTriangles[i]);
                if (distance < closestDistance)
                {
                    closestDistance = distance;
                    closest = i;
                }
            }
            if (closestDistance > this->options.maxDeviation)
            {
                withinDeviation = false;
            }
            if (!newTriangles.empty())
            {
                newTriNodes[closest].push_back(node);
            }
        }
    }
    return withinDeviation;
}


bool RSurfaceRemesher::isClose(const std::array<Vec,3> &triangle, uint surfaceID) const
{
    const double distance = this->options.maxDeviation;
    const Vec normal = normalized(cross(sub(triangle[1],triangle[0]),sub(triangle[2],triangle[0])));
    const Vec center = {(triangle[0][0] + triangle[1][0] + triangle[2][0]) / 3.0,
                        (triangle[0][1] + triangle[1][1] + triangle[2][1]) / 3.0,
                        (triangle[0][2] + triangle[1][2] + triangle[2][2]) / 3.0};
    const double radius = std::max({norm(sub(triangle[0],center)),norm(sub(triangle[1],center)),norm(sub(triangle[2],center))});

    std::vector<int> candidates;
    this->triangleTree->findNear(center,radius + distance,candidates);
    // Opposite side of a thin part must not be taken for the surface.
    candidates.erase(std::remove_if(candidates.begin(),candidates.end(),[&](int item)
    {
        return (this->originalSurfaceIDs[item] != surfaceID || dot(this->originalNormals[item],normal) < 0.1);
    }),candidates.end());
    return isCovered(triangle,this->originalTriangles,candidates,distance);
}


bool RSurfaceRemesher::isLineClose(const Vec &a, const Vec &b) const
{
    const double distance = this->options.maxDeviation;
    const Vec direction = normalized(sub(b,a));
    std::vector<int> candidates;
    this->lineTree->findNear(middle(a,b),0.5 * norm(sub(b,a)) + distance,candidates);
    candidates.erase(std::remove_if(candidates.begin(),candidates.end(),[&](int item)
    {
        return (std::abs(dot(normalized(sub(this->originalLines[item][1],this->originalLines[item][0])),direction)) < 0.5);
    }),candidates.end());
    return isCovered({a,b,b},this->originalLines,candidates,distance);
}


bool RSurfaceRemesher::isSmall(int t) const
{
    const std::array<int,3> &v = this->tris[t].v;
    for (uint k=0;k<3;k++)
    {
        if (this->findEdgeLength(v[k],v[(k+1)%3]) < this->smallLength)
        {
            return true;
        }
    }
    return (0.5 * norm(this->findNormal(v[0],v[1],v[2])) < this->smallArea);
}


double RSurfaceRemesher::findMinAngle(int v0, int v1, int v2) const
{
    return findTriangleMinAngle(this->points[v0],this->points[v1],this->points[v2]);
}


double RSurfaceRemesher::findEdgeLength(int a, int b) const
{
    return norm(sub(this->points[b],this->points[a]));
}


Vec RSurfaceRemesher::findNormal(int v0, int v1, int v2) const
{
    return cross(sub(this->points[v1],this->points[v0]),sub(this->points[v2],this->points[v0]));
}


std::vector<std::pair<int,int>> RSurfaceRemesher::findEdges() const
{
    std::vector<std::pair<int,int>> edges;
    edges.reserve(3 * this->tris.size());
    for (const Tri &tri : this->tris)
    {
        for (uint k=0;k<3 && tri.alive;k++)
        {
            edges.push_back(std::minmax(tri.v[k],tri.v[(k+1)%3]));
        }
    }
    std::sort(edges.begin(),edges.end());
    edges.erase(std::unique(edges.begin(),edges.end()),edges.end());
    return edges;
}


void RSurfaceRemesher::findEdgeTris(int a, int b, std::vector<int> &edgeTris) const
{
    edgeTris.clear();
    for (int t : this->vertexTris[a])
    {
        const std::array<int,3> &v = this->tris[t].v;
        if (v[0] == b || v[1] == b || v[2] == b)
        {
            edgeTris.push_back(t);
        }
    }
}


void RSurfaceRemesher::findNeighbors(int v, std::vector<int> &neighbors) const
{
    neighbors.clear();
    for (int t : this->vertexTris[v])
    {
        for (int n : this->tris[t].v)
        {
            if (n != v)
            {
                neighbors.push_back(n);
            }
        }
    }
    std::sort(neighbors.begin(),neighbors.end());
    neighbors.erase(std::unique(neighbors.begin(),neighbors.end()),neighbors.end());
}


void RSurfaceRemesher::findFeatureNeighbors(int v, std::vector<int> &neighbors) const
{
    this->findNeighbors(v,neighbors);
    neighbors.erase(std::remove_if(neighbors.begin(),neighbors.end(),[&](int n) { return !this->isFeature(v,n); }),neighbors.end());
}


bool RSurfaceRemesher::isFeature(int a, int b) const
{
    return (this->features.find(RSurfaceRemesher::edgeKey(a,b)) != this->features.end());
}


uint64_t RSurfaceRemesher::edgeKey(int a, int b)
{
    const std::pair<int,int> edge = std::minmax(a,b);
    return (uint64_t(uint32_t(edge.first)) << 32) | uint64_t(uint32_t(edge.second));
}
