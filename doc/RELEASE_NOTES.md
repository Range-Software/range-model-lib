## Unreleased

### Removed

- **TetGen** is no longer used. `RTetGen` is removed and **RMeshGenerator**
  always generates volume meshes with the Range mesh generator from
  `range-element-lib`. **RMeshInput** no longer has `getGeneratorType()`,
  `setGeneratorType()`, `getGeneratorName()`, `getOutputEdges()`,
  `setOutputEdges()` or the TetGen input parameter accessors, and
  `RModel::generateMeshTetGenInputParams()` is removed. The `TetGen` library is
  no longer linked

### Changed

- `RModel::fixSliverElements()` and `RModel::coarsenSurfaceElements()` use
  **RSurfaceRemesher** and change the surface only if its topology and shape are
  preserved. Both optionally return the number of elements which were kept.
  Triangles with coincident nodes are removed instead of being turned into lines.
  Only linear triangles are changed, coincident nodes are merged for all elements
- **RSurfaceReconstructor** does not split narrow curved facets longer than maximum
  edge length, whose pieces would be slivers. Their number is returned in
  `Statistics::nUnsplitStrips`
- **Sliver elements are defined by their smallest angle** instead of the longest to
  shortest edge ratio. `RModel::findSliverElements()` and
  `RModel::fixSliverElements()` take the minimum angle in radians. Elements with
  coincident corner nodes are slivers as before. New `RElement::findMinAngle()`
  returns the smallest corner angle of triangles and quadrilaterals, and the
  smallest face corner or dihedral angle of tetrahedra, so flat tetrahedra and cap
  triangles with edges of similar length are found as well

### Improvements

- **RSurfaceRemesher** new, used by `RModel::remeshSurfaces()`: feature preserving,
  curvature adaptive remeshing of triangulated surfaces by edge splits, collapses,
  flips and smoothing along the original surface. Every triangle is checked to lie
  within the maximum deviation of the original surface, and original nodes to lie
  within it of the new one
- **Surface and volume neighbor search uses a node to element table**.
  `RModel::findSurfaceNeighbors()` and `RModel::findVolumeNeighbors()` compare
  only elements sharing a corner node instead of all element pairs, run without
  locks and return neighbor lists sorted by element ID. Elements are neighbors
  when they share the same number of distinct corner nodes their side has (2 for
  surfaces, 3 for tetrahedra, 4 for hexahedra); tetrahedra and hexahedra are no
  longer paired depending on element order. This also removes a data race in the
  volume neighbor search. `RElement::isNeighbor()` now returns `false` for
  elements of different kinds (for example a triangle and a tetrahedron)
  instead of `true`
- Result-driven mesh sizes use spatial gradients of all variable components,
  including vector direction changes, rather than differences of magnitudes.
  Flat and negligible-gradient regions retain the coarsest requested size;
  constant fields produce finite sizes instead of dividing by zero. Element
  results are interpolated to nodes before gradient estimation

- Element intersection detection and intersection-point collection use a shared,
  operation-local bounding-box hierarchy and cached surface triangulations instead
  of scanning every element pair. Splitting rebuilds the hierarchy after each
  iteration changes the geometry
- Parallel intersection searches collect results per worker, avoiding concurrent
  reads and writes of shared intersection flags. Intersection points are sorted
  before tolerance merging, giving the same result across worker schedules.
  Progress is updated in batches rather than with an atomic increment per pair;
  the log reports candidate counts, geometry tests and preparation/search timings
- **RTriangle::intersects()** new: boolean intersection testing stops at the first
  accepted point for skew triangles. Coplanar and nearly parallel triangles retain
  the existing predicate, contact rules and tolerances
- **RMeshInput** selects the Range mesh generator by default. TetGen remains
  available through `setGeneratorType()`

### New features

#### Second order elements

- **RElement** new type `R_ELEMENT_TETRA2` (10 nodes); `R_ELEMENT_TRI2` and
  `R_ELEMENT_TRUSS2` are implemented. Shape functions are quadratic, geometry is
  straight-sided and taken from corner nodes. New `getOrder()`, `getLinearType()`,
  `getQuadraticType()`, `getNCornerNodes()`, `getNMidEdgeNodes()`,
  `getMidEdgeNodeCorners()` and `getLinearElement()`
- **RMeshInput** `getElementOrder()`, `setElementOrder()`; both mesh generators
  produce second order elements and remesh second order models from their corner
  nodes (TetGen with its `o2` switch)
- **RModel** `findElementOrder()`, `findCornerNodeBook()`, `convertToSecondOrder()`
  and `interpolateMidEdgeNodeValues()`

---

## Version 1.4.0

### Improvements

- **RMeshGenerator** can generate a volume mesh with the Range mesh generator from
  the new `range-element-lib`, as an alternative to TetGen. The generator is
  selected by **RMeshInput** (`getGeneratorType()`, `setGeneratorType()`,
  `getGeneratorName()`), TetGen remains the default. The Range mesh generator uses
  the quality mesh, radius/edge ratio, volume constraint, size function, tolerance,
  reconstruct and keep results settings; TetGen input parameters do not apply to it
- **RModelTetraMesh** new: converts `RModel` to input of the Range mesh generator
  and its output back to `RModel`
- **RMeshResultsInterpolator** new: interpolation of results to a new mesh, which
  was a part of `RTetGen`, is shared by both mesh generators
- **RMeshGenerator** reports pulsing progress while converting a model to Range mesh
  input and converting the generated mesh back. Conversion status text matches the
  log, progress resumes after result interpolation, and exceptions finalize the
  progress indicator

### Dependencies

- `range-element-lib` is required

---

## Version 1.3.0

### Improvements

- **RSupportReaction** new: total reaction force of one support, with the type and
  name of the supporting entity
- **RResults** holds the support reactions and the total applied load
  (`getSupportReactions()`, `getAppliedLoad()`, `setSupportReactions()`,
  `clearSupportReactions()`). They are results: copied with the model, removed by
  `removeAllVariables()` and `clearResults()`, and saved in the model file after
  the variables
- **RProblem::getSolveAfterProblemTypeMask()** new: problem types which should
  be solved first when present, because their results are used
- **RProblem::sortTypesByDependency()** also honours the solve-after order
- **RProblemTaskItem::generateDefaultTree()** rewritten on top of the sorted
  order, it no longer omits *Heat transfer in fluids* and sets the default
  iterations for flow and radiation
- **RProblemTaskItem** added `hasDefaultLayout()`, `getNeedsIterations()` and
  `getDefaultNIterations()`
- **REntityGroupData** added the *draw boundary conditions* display flag
  (`getDrawBoundaryConditions()`, `setDrawBoundaryConditions()`, default off),
  saved with the entity display properties
- **RModel::readFileVersion()** new: returns the file format version of a model
  file by reading only its header, following link files to the model they point
  to (at most 32 links, so a link cycle is reported as an error)
- **RModel** reading a model file whose file format version is newer than
  supported logs a warning that the file may not be read correctly
- **RModel::findSmoothedVariable()** new: averages an element variable at nodes
  for display, returning **RSmoothedVariable** with a value for each element
  corner, the smoothed range and the original element range. The model and its
  results stay unchanged:
  - elements are averaged only with elements of the same kind and with equal
    material properties, and surfaces and lines also with equal thickness or
    cross area, so values stay separate across these boundaries
  - on volumes, von Mises, normal and shear stress are calculated from the
    averaged stress components when all six exist. On surfaces and lines their
    values are averaged directly, as components are in local element frames
  - surfaces without thickness and lines without cross area take their values
    from the elements around them
- **RElement::findClosestPoint()** new: returns the distance from a node to the
  closest point of the element and the weights of element nodes at that point
- **RMeshGenerator** fixed results kept when generating a mesh:
  - a new node missing the old mesh by rounding, or outside of it, kept the value
    of an unrelated node. It now takes values from the closest element
  - new point, line and surface elements kept values of unrelated elements or
    zero. They now take values from the same kind of old element
  - each position is searched only once and not for every variable
- **RMeshGenerator** fixed points and lines lost when generating a mesh. Lines may
  be split by the new mesh, and their elements on existing edges stay on them.
  Nodes of points keep their position also when an existing volume mesh is refined
- **RElement::interpolate()** fixed swapped node weights on line elements, which
  returned the value of the opposite node at each end of a line
- Added unit tests `tst_entity_group_data`, `tst_model_file_version`,
  `tst_smoothed_variable`, `tst_mesh_keep_results` and `tst_mesh_points_lines`
- **RModel** header forward declares **RModelMsh** and **RModelRaw**, and
  `rml_interpolated_element.h` forward declares **RVariable**, instead of including
  their headers. Unused includes are removed from public headers and source files
  and tests include `<QTest>` instead of the larger `<QtTest>`. Code that received
  these headers through this library has to include them directly

### Bug fixes

- ASCII files (`.ram`) could not be read back. Boolean values were written as the
  raw characters 0x00 and 0x01 and read inverted, and the reader did not skip the
  end of the previous line, so the values that followed failed to read. Booleans
  are now written as `0` and `1`; the old characters are still read, with their
  correct meaning
- **RModelData** left the *selected* flag undefined, and **RCondition** the
  *apply on point / line / surface / volume* flags and the problem type mask, so
  environment and initial conditions saved undefined bytes. They are now
  initialized. Booleans are also written as 0 or 1 whatever byte they hold, and
  any byte other than 0 read from a binary file is taken as true, so files saved
  by older versions with undefined bytes load with defined values

### File format

- Model file version raised to **1.5.0**. Files newer than 1.4.0 carry the
  entity *draw boundary conditions* flag; older files load with it off. This is
  a breaking change: software supporting file version 1.4.0 or older cannot
  read 1.5.0 files correctly
- Support reactions are saved at the end of the model file, which stays at
  version **1.5.0**. Files saved without them are read as having none, and
  software that does not know them stops reading before them

---

## Version 1.2.0

### Improvements

#### Problem setup

- **RProblemTaskItem** added `cvgValue` (default `1e-5`): a task group stops
  iterating once every task converges below it; zero or less runs all
  `nIterations` as before. Older models load with the default, so the early
  exit applies to them too
- **RAcousticSetup** new class, part of **RProblemSetup**, selecting transient
  or harmonic acoustic analysis and holding the frequency sweep and the sound
  pressure level reference pressure
- **RParticleSetup** new class, part of **RProblemSetup**, holding the
  contaminant *maximum saturation* `[kg/m^3]`; zero (default) means unlimited,
  and *diffusion coefficient* `[m^2/s]`; zero (default) means no diffusion
- **RStressSetup** new class, part of **RProblemSetup**, holding the transient
  stress analysis type (*Dynamic*, the default, or *Quasi-static*), the
  Hilber-Hughes-Taylor alpha (`-1/3` to `0`, default `0`) and the lumped mass
  flag (default off)
- **RProblem** acoustics is back in `R_PROBLEM_ALL`, so the application offers it
- **RProblem** *Flow through porous media* (`R_PROBLEM_POTENTIAL`) added to
  `R_PROBLEM_ALL` now that range-solver-lib implements it
- **REigenValueSolverConf** methods `Arnoldi` and `Rayleigh` renamed to
  `SubspaceIteration` and `InversePowerIteration` to match the algorithms used

#### Materials

- **RMaterial** added JSON file format support
- **RMaterial::isFluid()** new: gas and liquid states are fluids, solids are not;
  an unspecified state (every shipped database material) is a fluid if it has a
  dynamic viscosity. The heat solver uses it to leave fluid domains to the fluid
  heat solver
- **RMaterialProperty** added *Acoustic damping factor*; *Speed of sound* is
  offered for acoustics as an alternative to deriving it from the modulus of
  elasticity and density
- **RMaterialProperty** properties can be optional per problem type
  (`getOptionalProblemTypeMask()`); `getRequiredTypes()` returns only those a
  solver truly needs, so acoustics accepts either speed of sound or modulus of
  elasticity
- **RMaterialProperty** added *Rayleigh mass damping coefficient* `[1/s]` and
  *Rayleigh stiffness damping coefficient* `[s]`, optional for stress analysis
- **RMaterial::validForProblemType()** and the material file specification
  list only the required properties (`getRequiredTypes()`), so a material is no
  longer reported invalid for missing an optional one
- **RMaterialProperty** *Dynamic viscosity* is required for flow through porous
  media, next to *Permeability to fluids* and *Density* (Darcy's law needs the
  viscosity of the pore fluid). A material with only a permeability and a
  density is no longer valid for it

#### Boundary and initial conditions

- **RBoundaryCondition** added *Acoustic impedance*; *Absorbing boundary* gained
  an absorption coefficient and no longer applies to volumes; acoustic
  *Velocity* may also be applied to points and lines
- **RBoundaryCondition** *Forced convection* gained *Fluid temperature*, used
  only where the fluid heat solver provides no temperature, so surfaces
  bordering no meshed fluid can still be convected
- **RBoundaryCondition::getDefaultComponentValue()** new. *Forced* and *Natural
  convection* start with dry air properties at 20 degrees Celsius (density,
  dynamic viscosity, heat capacity, thermal conductivity, ideal gas expansion
  coefficient); other conditions keep their variable's initial value
- **RBoundaryCondition** added an *explicit local direction* flag; when set, the
  stored local direction replaces the one derived from the entity geometry.
  Existing models load with it clear
- **RBoundaryCondition** added *Particle flux (unit area)* (Neumann,
  *Particle flux* `[kg/(m^2*s)]`) and *Particle mass transfer* (Robin, *Mass
  transfer coefficient* `[m/s]` and *Ambient particle concentration*
  `[kg/m^3]`) for contaminant dispersion, both on surfaces. Conditions are
  stored by id, so models saved before keep their conditions
- **RVariable** *Particle flux* units corrected from `kg/(m^3*s)` to
  `kg/(m^2*s)` (it was not used before); added *Mass transfer coefficient* and
  *Ambient particle concentration*
- **RBoundaryCondition** *Pressure (implicit)* is no longer offered for flow
  through porous media; it is a free surface pressure of the incompressible
  flow solver with no meaning for Darcy flow
- **RInitialCondition** added *Velocity potential / s*, setting the initial
  acoustic pressure of a transient analysis
- **RInitialCondition** *Velocity* no longer offered for stress problems (never
  read by the stress solver)
- **RInitialCondition** added *Structural velocity* (`ic-structural_velocity`,
  components *Structural velocity in X/Y/Z direction*), the initial velocity of
  a dynamic stress analysis

#### Results and display

- **RVariable** added acoustic absorption coefficient, damping factor,
  impedance, intensity, phase, sound pressure level and imaginary velocity
  potential
- **RVariable** added *Relative saturation* (`N/A`), the contaminant
  concentration divided by the maximum saturation
- **RVariable** added *Structural velocity* (with X/Y/Z components) and
  *Structural acceleration*, results of a dynamic stress analysis, and the two
  Rayleigh damping coefficients
- **RVariable** individual stress components and *Force* are now results of
  stress analysis, not only modal analysis
- **RVariable** *Pressure* and *Velocity* are also variables of flow through
  porous media, so they can be selected for its monitoring points
- **RModel::write()** numbers result records of a harmonic acoustic analysis by
  swept frequency
- **REntityGroupData::findVariablesByDisplayType()** new, returning all
  variables with a display type, not just the first
- **REntityGroupData::clearVariableDisplayType()** new, removing a display type
  from all variables of an entity, since only one variable can be displayed as
  scalar or applied as displacement
- **RModel::findVariablePositionByDisplayType()** new, resolving an entity's
  display type to a variable the model actually holds
- Class **RFileManager** changed to namespace **RFileUtils**

#### Geometry exchange

- **RModelStep** new class reading and writing STEP (ISO 10303-21) files.
  Reading triangulates B-rep solids and shells (elementary, B-spline, extruded,
  revolved and offset surfaces with trimming loops in parameter space),
  faceted B-rep and AP242 tessellated geometry, follows assembly placements and
  mapped items and converts lengths to meters. Each solid or shell becomes one
  body. Writing stores each body as planar faceted B-rep - closed bodies as
  manifold solids, open bodies as shell based surface models
- **RModel** converts from **RModelStep** (one surface per body) and exports to
  it (one body per surface)
- **RStepFile** new ISO 10303-21 exchange structure parser, **RStepCurve** and
  **RStepSurface** geometry, **RStepTessellator** face triangulation and
  **RConstrainedDelaunay** planar constrained Delaunay triangulation

#### Surface normals

- **RModel::syncSurfaceNormals()** gives touching coplanar elements of a surface
  the same orientation, including elements meeting at T-junctions where a node of
  one element lies on an edge of another. Coplanar elements are grouped first and
  groups are synchronized with each other over shared edges, preferring edges
  shared by two elements over edges shared by more of them
- Normals are oriented to point outwards. Parts of a surface connected over edges
  shared by two elements are oriented by casting rays from both sides of their
  largest elements - the side from which rays escape the model is outside, with
  the parity of crossed elements used when no ray escapes. Parts which cannot be
  oriented this way, such as internal faces shared by two bodies of a multi-body
  model, take the orientation from their neighbors
- Added a test

### Bug fixes

- **RModel::removeNodes()** removed a second node: the removed node becomes unused
  with its last element and was removed once more with the element.
  **RModel::removeElement()** takes a new `removeUnusedNodes` argument (default
  true) to keep unused nodes
- Closing the hole left by a removed node left gaps or created overlapping
  triangles. **RPolygon** computes its normal with Newell's method, robust to
  reflex corners and to nodes which are not coplanar, and triangulates by cutting
  ears - convex corners whose triangle contains no other node - choosing the best
  shaped triangle first. Patch elements are added to the surface of the removed
  element with the closest normal. Added a test

- **RTimeSolver::harmonizeTimesWithInput()** restarting a transient run from a
  steady solution continued from the placeholder time of the steady model,
  `1.0 + 0.001 s`, ignoring the start time, so every time (and every time
  table of a condition) was shifted by `1.001 s`. A restart from a state with
  no computed time step (current time step and computed time both zero) now
  places that state at the start time and the first step at
  `start + dt`; restarting an interrupted transient run still continues from
  its current time step. Added a test

- **RSparseMatrix::mlt()** indexed the vector by storage position instead of
  column and accumulated onto the existing result, giving wrong products for
  any matrix not fully populated; this broke the eigenvalue solver and thus
  modal analysis
- Electrostatic variable units corrected: **Relative permittivity** `C^2` to
  `N/A` (dimensionless), **Charge density** `C` to `C/m^3`, **Electric energy**
  `J` to `J/m^3`, **Joule heat** `W` to `W/m^3`. Units only affect display and
  solver log statistics; no stored data changes
- **Magnetic field** variable registered under magnetostatics instead of
  electrostatics, which never computes it
- **Particle concentration** and **Particle rate** variables registered under
  contaminant dispersion instead of fluid flow, which never uses them
- **RModel::findVariableByDisplayType()** skips display entries for variables
  the model does not hold (left over from a previously solved problem type),
  which previously hid a valid second entry
- **RConditionComponent** *enabled* flag was uninitialised on default
  construction; it now defaults to true, as model files assume
- **RModel::breakIntersectedElements()**:
  - no longer asserts in `RElement::setNodeId()` when removing coincident
    duplicate point elements; they are removed with degenerated elements
  - ignores intersection points that are already vertices of the element, which
    broke nothing and made models with shared vertices find the same
    intersections on every iteration
  - geometric tolerance is now `1e-9` of the bounding box diagonal, clamped to
    a thousandth of the shortest distance between two element nodes and floored
    at the former fixed `2.2e-14`, so results no longer depend on model units;
    the value is logged
  - stops when no element could be broken or the intersected element count is
    unchanged for three iterations (both logged), and logs elements broken per
    iteration
  - node merge loop no longer underflows its index on a model with no nodes

### File format

- Model file version raised to **1.3.1**. Files from 1.3.0 on carry the acoustic
  setup and the boundary condition explicit local direction flag; files newer
  than 1.3.0 carry the task group `cvgValue`. Older files still load, with
  defaults for missing fields
- Model file version raised to **1.3.2**. Files newer than 1.3.1 carry the
  particle setup; older files load with saturation unlimited
- Model file version raised to **1.4.0**. Files newer than 1.3.2 carry the
  stress setup; older files load with a dynamic transient analysis, no HHT
  dissipation and consistent mass

---

## Version 1.0.1

### Improvements

- Added unit tests based on QTest framework

### Bug fixes

- **RTriangle::findLongestEdgeLength():** now returns the longest edge.

---

## Version 1.0.0

### Improvements

- **RSparseVector::addValue():** linear search (`std::find`) and full re-sort on every
  new entry replaced with binary search (`std::lower_bound`) and a single sorted
  insert, reducing per-call complexity from O(n log n) to O(log n + n) while
  keeping the vector sorted.
- **RSparseVector::addVector():** loop of per-entry `addValue()` calls replaced with a
  two-pointer O(n+m) sorted merge; eliminates the dominant cost in the per-thread
  matrix reduction loop in all solvers.
- **RSparseVector/RSparseMatrix:** added APIs to zero numeric values while
  preserving sparse indexes, add values by cached sparse position, and merge
  values for matrices with identical sparsity patterns. These support reusable
  sparse matrix patterns in solver assembly.
- **RSparseMatrix::findColumnPosition():** lookup now delegates to the sorted sparse
  vector binary search instead of copying row indexes and scanning them linearly.
- **RShapeGenerator::generateArrow():** hardcoded 8-point octagonal cone replaced
  with a parametric cos/sin loop over 16 sides, doubling cone smoothness while
  reducing code size.

### Bug fixes

- **RSurface::findAverageNormal():** now weights each element's normal by its area instead of averaging all normals equally.
