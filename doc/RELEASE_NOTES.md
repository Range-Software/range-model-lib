## Version 2.1.0

### Compatibility

- File format version is raised to **1.5.3**. Stream lines are saved with their line width and
  problem setup with its fluid setup; files of older versions are read as before
- View factor files have version **1.6.0**, separate from the version of model files. New
  `RViewFactorMatrixHeader::getVersion()` returns the version of the file, as view factors of older
  versions have to be computed again
- Unit of `R_VARIABLE_HEAT_RADIATION` is `W/m^2` instead of `W`

### Improvements

- **RFluidSetup** new class, returned by `RProblemSetup::getFluidSetup()`: turbulence model of
  the fluid flow, `R_TURBULENCE_MODEL_NONE` (default), `R_TURBULENCE_MODEL_ZERO_EQUATION` or
  `R_TURBULENCE_MODEL_K_EPSILON`, turbulence intensity of the inflow, and tracking of the interface
  between two fluids, which is off by default
- `R_VARIABLE_VOF` is named *Volume fraction* and belongs to computed variables of fluid flow
- **RBoundaryCondition** new type `R_BOUNDARY_CONDITION_VOLUME_FRACTION`, *Volume fraction (inflow)*, says
  which of two fluids enters through a surface. It is used together with the condition which
  lets the fluid in, so `getConflictTypes()` does not include it. Added unit test
  `tst_boundary_condition`
- New variables `R_VARIABLE_TURBULENT_DISSIPATION_RATE`, `R_VARIABLE_TURBULENT_KINETIC_ENERGY`,
  `R_VARIABLE_TURBULENT_VISCOSITY` and `R_VARIABLE_Y_PLUS`
- **RMatrixSolverConf** has 200 inner iterations of GMRES by default instead of 10. Models saved
  by older versions keep their number
- **RStreamLine** new `getLineWidth()` and `setLineWidth()`: width of the drawn line in
  pixels, from 1 (default) to 16
- **RModel** new `fromJson()` and `toJson()`: convert a model to a Json object and back.
  The object holds everything saved in the binary model file, and also the point sizes of
  scalar fields:
  - classes the model consists of (nodes, elements, entity groups, conditions, problem
    setup, results and others) have their own `fromJson()` and `toJson()`, as **RMaterial**
    already had
  - missing values and values of a wrong type keep their defaults
  - numbers which are not finite are stored as strings `"nan"`, `"inf"` and `"-inf"`
  - `fromJson()` does not check the mesh or repair element neighbors as `RModel::read()`
    does
- `RModel::read()` and `RModel::write()` support Json files with extension `json`, returned
  by new `RModel::getJsonFileExtension()`:
  - time steps, modes and frequencies are written to separate files, as with binary files
  - files are written without indentation and line breaks, unless it is changed with new
    `RModel::setJsonCompact()`. Reading a file sets it to the layout of that file
  - files with extension `json.gz` are compressed by gzip, see
    `RModel::getJsonFileExtension()`. A compressed file is recognized by its content when
    it is read
  - files with invalid references to nodes or elements are refused
  - element neighbors are calculated if they are missing
- Model files are always whole models. `RModel::write()` no longer writes a link file which
  points to the last written record:
  - the model file is a copy of the last written record, and a model without records is
    a single file, without `model-00000.rbm`
  - links written by older versions can still be read. View factor matrix files keep
    their links
  - `RModel::writeLink()` is removed. `RModel::writeRecord()` new method writes one record
    and leaves the model file as it is
- `RModel::write()` throws an error if a binary or ASCII file could not be completed, for
  example on a full disk
- `RModel::removeRecords()` new method removes files with records. The one to which the model
  file of an older version points becomes the model file. `RModel::readLinkTarget()` returns
  the target of a link file
- **RStreamLineTracer** new class traces stream lines. Path is integrated
  by the Dormand-Prince 5(4) method with adaptive step, and each step ends at element
  faces. `RModel::createStreamLine()` uses it instead of one straight step per element
- `RModel::createStreamLine()` ends lines which are longer than 100 diagonals of the model
  or have more than 100000 segments, and lines which return to their start
- Element variables are averaged to element corners by a least squares fit of elements of
  the same material around each node. Where vectors of two materials point against each
  other the line continues along their interface
- Entities read from Json without a name get the default name of their class
- `RFileUtils::getExtension()` returns `json.gz` as one extension
- Time step number in file names has 8 digits instead of 5 (`model-00000012.rbm`):
  - `RFileUtils::getFileNameWithTimeStep()` and `getFileNameWithOutTimeStep()` no longer
    have the `numberWidth` parameter. Names with 5 digits are still recognized
  - new `RFileUtils::findFileNameWithTimeStep()` and `findFilesWithTimeStep()` find existing
    files with both 8 and 5 digits
- **RIso** initializes its variable type and value, which were undefined until set
- Numbers in ASCII files are written with as many digits as are needed to read back the same
  number, instead of 6 significant digits
- `RFileIO::toQuotedString()` new method prepares text for ASCII files
- Added unit tests `tst_file_utils`, `tst_model_ascii`, `tst_model_json` and `tst_stream_line`

### Bug fixes

- ASCII model files (`.ram`) could not be read back if they had cuts, isosurfaces, a double
  quote in a name, or white space in the name or units of a variable, in the name of a value
  range or in the path to the view factor matrix file
- `RElement::createInterpolatedElement()` by value:
  - edge between the second and the fourth node of a tetrahedron was cut with the value
    difference of another edge, so most isosurface elements had wrong nodes
  - a node with exactly the searched value counts as above it. A side or an edge with this
    value is returned only for the element below it, and elements touched only at a node or
    along an edge of a tetrahedron are empty
- `RElement::findVolume()` returned true for `R_ELEMENT_WEDGE1` and `R_ELEMENT_HEXA1` without
  finding the volume. It returns false, as these elements are not implemented

---

## Version 2.0.0

### Compatibility

- **TetGen is no longer used** and the `TetGen` library is not linked. `range-element-lib`
  is required instead:
  - `RTetGen` and `RModel::generateMeshTetGenInputParams()` are removed
  - **RMeshInput** no longer has `getOutputEdges()`, `setOutputEdges()` and the TetGen input
    parameter accessors
- **Sliver elements are defined by their smallest angle** instead of the longest to shortest
  edge ratio. `RModel::findSliverElements()` and `RModel::fixSliverElements()` take the
  minimum angle in radians
- `RElement::isNeighbor()` returns `false` for elements of different kinds, such as a
  triangle and a tetrahedron, instead of `true`

### Highlights

- **Range mesh generator** - volume meshes are generated by `range-element-lib`
- **Second order elements** - quadratic lines, triangles and tetrahedra
- **Surface remeshing and reconstruction** - well shaped surface elements with the shape
  preserved
- **Faster neighbor and intersection search** on large models

### Improvements

#### Volume mesh

- **RMeshGenerator** generates volume meshes with the Range mesh generator and reports
  progress also while the model is converted to its input and back
- **RModelTetraMesh** new: converts `RModel` to input of the Range mesh generator and its
  output back to `RModel`
- **RMeshResultsInterpolator** new: interpolation of results to a new mesh, which was a part
  of `RTetGen`
- Result-driven mesh sizes use spatial gradients of all variable components, including
  changes of vector direction, rather than differences of magnitudes. Areas with constant
  results keep the coarsest requested size, and element results are interpolated to nodes
  first

#### Second order elements

- **RElement** new type `R_ELEMENT_TETRA2` (10 nodes); `R_ELEMENT_TRI2` and
  `R_ELEMENT_TRUSS2` are implemented:
  - shape functions are quadratic, geometry is straight-sided and taken from corner nodes
  - new `getOrder()`, `getLinearType()`, `getQuadraticType()`, `getNCornerNodes()`,
    `getNMidEdgeNodes()`, `getMidEdgeNodeCorners()` and `getLinearElement()`
- **RMeshInput** new `getElementOrder()` and `setElementOrder()`. Second order models are
  remeshed from their corner nodes
- **RModel** new `findElementOrder()`, `findCornerNodeBook()`, `convertToSecondOrder()` and
  `interpolateMidEdgeNodeValues()`

#### Surface mesh

- **RSurfaceRemesher** new, used by `RModel::remeshSurfaces()`: replaces surface triangles
  with well shaped ones of size given by curvature:
  - edges are split, collapsed and flipped, and nodes are moved along the original surface
  - the new surface stays within the maximum deviation of the original one, and original
    nodes within the same distance of the new one
  - sharp edges, borders of surfaces and shared nodes are preserved
- **RSurfaceReconstructor** new, used by `RModel::reconstructSurfaces()`: merges coplanar
  triangles and removes slivers and nodes which do not define the shape, with optional
  Delaunay flips and quality meshing. Narrow curved facets longer than the maximum edge
  length are not split, as their pieces would be slivers; their number is returned in
  `Statistics::nUnsplitStrips`
- `RModel::fixSliverElements()` and `RModel::coarsenSurfaceElements()` change the surface
  only if its topology is preserved and its shape stays within a limit. Both optionally
  return the number of elements which were kept. Only linear triangles are changed

#### Sliver elements

- **RElement::findMinAngle()** new: returns the smallest corner angle of triangles and
  quadrilaterals, and the smallest face corner or dihedral angle of tetrahedra. Flat
  tetrahedra and cap triangles with edges of similar length are found as well
- **RModel** new `findElementMinAngle()` and `isSliverAngle()`. Elements with coincident
  corner nodes are slivers as before

#### Neighbor and intersection search

- `RModel::findSurfaceNeighbors()` and `RModel::findVolumeNeighbors()` compare only elements
  sharing a corner node instead of all element pairs, and return lists sorted by element ID.
  Elements are neighbors when they share as many corner nodes as their side has
- Element intersections are searched with a bounding box hierarchy instead of testing every
  element pair. The result does not depend on the number of threads, and the log reports
  candidate counts and timings
- **RTriangle::intersects()** new: tests an intersection without finding all its points

### Bug fixes

- Volume neighbor search had a data race, and paired tetrahedra with hexahedra depending on
  the element order
- `RModel::fixSliverElements()` could turn removed triangles into line elements
- Result-driven mesh sizes of constant results were calculated with a division by zero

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
