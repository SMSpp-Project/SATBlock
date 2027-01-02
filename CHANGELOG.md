# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- `tools/install_sat_solvers.sh` builds CaDiCaL (its 3.0 series, as the
  release build of 3.1 asserts that its clauses fit in 8 bytes, which they
  do not where a long has 32 bits) and MiniSat in MSYS2 too, from their
  sources, and the imported target of CaDiCaL links the PSAPI of Windows,
  which CaDiCaL needs there (since SMS++ 0.9.0); it builds the library of
  CaDiCaL alone, without its testers

- `SATBlock::chg_active()`, with a `Range` or a `Subset`, switches clauses
  off (0) and on (1): a clause that is off behaves as a soft clause of
  weight 0, its weight being kept for when it is switched on, and the
  change is the `SATBlockMod` of type `eChgWeight` of the effective weights;
  `is_active()` tells whether a clause is on, and the optional byte variable
  `"Active"` of the netCDF format says which clauses are off (absent if all
  are on, `"Weights"` keeping the weights of those that are off)

- `SATBlock` registers `chg_weights`, `chg_costs` and `chg_active` in the
  methods factory of `Block`, each with a `Range` and with a `Subset`, as
  `"SATBlock::<name>"`, and the getters that mirror them, `get_weights`,
  `get_costs` and `get_active`, with a `std::span` to write into, so that a
  `SATBlock` can be the inner Block of a `StochasticBlock` or of a
  `TwoStageStochasticBlock`, whose scenarios change its weights, its costs
  and its clauses that are on through `SimpleDataMapping`

- `tools/makefile`, which builds `satgen` and `satpart` with `makefile-c`
  and installs them as `smspp_satgen` and `smspp_satpart`
- `tools/install_sat_solvers.sh`, which installs CaDiCaL or MiniSat, one
  per call (`--backend=cadical`, `minisat`), in place of the code of
  `INSTALL.sh` of the umbrella, which calls it: CaDiCaL 3.0.1, the release
  of the vcpkg registry of SMS++, and MiniSat 2.2.1, the latest release of
  stp/minisat (`--version` another one), the same options and directories
  (`$HOME/<name>` by default), CaDiCaL from its package where there is one,
  and on macOS both from Homebrew, with the contract of the installers of
  the modules of SMS++ (`--prefix`, `--version`, `--jobs`, `--system`,
  `--env-file`, the set-aside of a new clone whose build fails, exit 3 out
  of Linux and macOS); `tools/install_sat_solvers.ps1` exits with 3, since
  on Windows MiniSat comes from vcpkg and CaDiCaL is not installed

- `intTrace` of `SATSolver` makes the SAT solver report each step of its
  search (decision, propagation, conflict, backtrack, model) to the handlers
  of the new event `eSATSearch`, which read it by `get_search_step()`, and
  `get_search_statistics()` gives the decisions, conflicts and propagations
  of the search: `CaDiCaLSATSolver` follows the search by an
  `ExternalPropagator` of CaDiCaL that observes all the variables, and
  counts only with `intTrace`, `MiniSATSolver` gives the counters that
  MiniSat keeps and no step

### Changed

- the helpers of the toolchains of `tools/install_*.sh` (`.ps1`) read the
  columns `license` and `users` of `packages.tsv`, the same as in the
  installers of the other modules and in `INSTALL.sh` (`INSTALL.ps1`)

- `tools/install_sat_solvers.sh` and `.ps1` take `--toolchain`
  (`-Toolchain`), the toolchain of `toolchains.tsv` of the umbrella that
  `INSTALL.sh` and `INSTALL.ps1` give them (by default the one of the
  system): CaDiCaL and MiniSat are built with its compiler, and their
  packages (`libcadical` and `libminisat` of `packages.tsv` of the
  umbrella) are installed by its package manager, in place of the calls to
  apt and Homebrew of the script; `.ps1` refuses an argument that is none
  of its parameters, which it took by position

- `tools/install_sat_solvers.sh` takes the latest releases of CaDiCaL and
  MiniSat at run time, and the fallbacks of their records of `deps.tsv` of
  the umbrella when the latest cannot be read, in place of the versions
  written in it

- the makefiles declare `CaDiCaLSATSolver` and `MiniSATSolver` by
  `SMSppSOplugin` of the core: wherever the objects of the module go in its
  shared library, each is a plugin of its own, linked to CaDiCaL and MiniSat,
  which the library of the module and the programs that link it no longer are
  [see `lib/makefile-shared` of SMS++]

- with the shared libraries `CaDiCaLSATSolver` and `MiniSATSolver` are each
  in a plugin of its own [see `smspp_backend()` in `SMSppModule.cmake` of
  SMS++], the only binaries that link CaDiCaL and MiniSat, which a program
  loads when it asks the factory for them: the library of the module and
  the programs that link it no longer need CaDiCaL and MiniSat; a program
  that derives from one of them links its target,
  `SMS++::CaDiCaLSATSolver` or `SMS++::MiniSATSolver`

- the makefiles give the shared library of the module by default, a DLL on
  Windows, as CMake does, and its objects with `SMSppSTATIC` [see
  `lib/makefile-shared` of SMS++]

- the library is kept in whoever links it by a source that calls its
  `SMSpp_force_load_` function, the tests and the tools take the static
  libraries whole by the `WHOLE_ARCHIVE` feature of CMake and copy the DLLs
  next to them only where there are any, and the installed run-time path is
  the one of `smspp_install_rpath()`, with no test on the system or on the
  compiler [see `SMSppModule.cmake` of SMS++]; CMake 3.24 or later is needed

- the Doxygen of `SATSolver` gives OLL with its formulas (the weighted
  MaxSAT problem, the relaxation of a core and the update of the lower
  bound, the totalizer and the condition of the hardening), the full
  references of OLL, of the stratification, of the totalizer, of the
  weight-aware core extraction and of RC2 (whose trimming, minimization and
  hardening are those of OLL here), and says that the restart and the cores
  kept across it are our construction

### Removed

- `SATBlockML`, with `GQSATBranchRule`, and `SATResidualGraph`, the graph of
  Graph-Q-SAT that it read: a policy learned on the graph of the CDCL search
  of Graph-Q-SAT did not fit the MaxSAT representation of a `SATBlock`; the
  module no longer looks for Torch

### Fixed

- `tools/install_sat_solvers.ps1` stops when `choco install` fails,
  in place of going on without the package

- `SATSolver::compute()` `read_lock()`s the `SATBlock` for the whole call
  by a `BlockLock`, unless its identity owns it already (as lent to it), as
  `Block.h` asks of a `Solver` that reads its `Block`: a write lock of
  another thread makes it wait, one of another owner in its thread makes it
  return `kBlockLocked`, and an exception gives the `SATBlock` back

- `SATBranchRule::make()` reads the factory of the rules under the shared
  lock of the factories of SMS++ (`SMSpp_factory_mutex()`), as `new_Block()`
  and `new_Solver()` do, and makes the rule out of it, while before it read
  it with no lock, racing with a plugin that registers a class in it, which
  a thread may be loading meanwhile under the exclusive lock

- `SATSolver::compute()` holds the mutex of the `Solver` by a
  `std::lock_guard`, so that an exception of what it calls no longer
  leaves the `Solver` locked

- the Doxygen of `SATBlock::print()` says that with `'C'` it writes WCNF
  when some clause is soft or there are costs, and DIMACS CNF only
  otherwise, and what `load()` reads back of it

- the protected `set_weight()` of a clause of `SATBlock` is
  `set_clause_weight()`, so that `Block::set_weight()` is in view on a
  `SATBlock`

- `SATSolver` and `CaDiCaLSATSolver` keep in view the `get_*_par()` by name,
  which those by index they redefine hid when the class is the static type
  of the call

- the Doxygen of `SATSolver` gives the stratification of Ansotegui, Bonet,
  Gabas and Levy as a paper of CP 2012, as it is, not of SAT 2012

- `FindMiniSat.cmake` looks for MiniSat first where vcpkg puts it, alone,
  with its debug library for the Debug configuration, where a build of
  several configurations took the debug one for every configuration.

## [0.4.0] - 2026-11-16

### Fixed

- the installed module `smspp.satblock` could not be imported, since its
  package gave the interface of the module the target of the library by its
  name in the build tree, which an installed package does not have

- `SATBlock.h` and `smspp_satpart` compile without warnings under `-Wall`:
  the `load()` of a stream no longer hides `Block::load()` of a file name,
  and the `else` in the aggregation of the graph of `smspp_satpart` is
  braced with the `if` it belongs to
- the configuration no longer warns that policy CMP0144 is not set when
  `MINISAT_ROOT` or `CADICAL_ROOT` is given: they are also prefixes of
  `find_package()`

## [0.3.1] - 2026-11-03

### Fixed

- `get_objective_sense()` gives the minimization of the weighted MaxSAT
  whatever of the abstract representation has been generated: with only
  the x, which have no Objective, it gave `Objective::eUndef`, and a
  `BranchAndXSolver` on the `SATSolver`, which reads there the sense of the
  problem, took the bounds as those of a maximization, never pruned a node
  and branched on one whose x were all fixed

## [0.3.0] - 2026-11-03

### Added

- the tester checks what each physical Modification says it changes
  (`changes()`) against what the change does to the model, written down in
  the tester, for every type of `SATBlockMod` and for clauses turning
  hard and soft

- the makefiles build the C++20 module `smspp.satblock` when `SMSppMOD` is
  not empty (e.g., `make SMSppMOD=1`), with clang++ 16 or later [see
  `lib/makefile-mod` of SMS++]

- the C++20 module `smspp.satblock` (`src/SATBlock.cppm`), which exports
  every name that the headers declare at namespace scope and re-exports
  `smspp`, so that a source file can write `import smspp.satblock;` in place
  of the `#include` of the headers; it is built with the CMake option
  `SMSpp_BUILD_MODULE`, as the target `SMS++::SATBlock_module`.
  `GQSATBranchRule`, which needs Torch, is not in it

### Changed

- `MiniSATSolver` builds also with the fork of MiniSat that vcpkg carries
  (master-keying/minisat, whose `l_True` and `l_False` are macros and whose
  final conflict is a vector instead of a set), which is the one it has on
  Windows

- the README points to the installation guide of the wiki
  (Installing-SMS++) for the channels that distribute SMS++

- the Modification of the module say what they change to the constructor
  of `Modification`, since `changes()` is no longer virtual and returns
  that value, which whoever forwards them can refine with `set_changes()`

- the pipeline builds the module also with its makefiles, after CMake, and
  runs on a change of the makefiles too [see `ci/makefile` of the umbrella]

- `SMSpp_BUILD_MODULE` no longer stops the configuration when the C++20
  module cannot be built, i.e., with a CMake older than 3.28, a generator
  other than Ninja or Visual Studio, a compiler other than Clang 16 (with
  `clang-scan-deps`) or MSVC 19.34, or a module it imports that is not
  there: the option is turned off with a warning that says why, and the
  build goes on with the headers [see `cmake/CheckModule.cmake` of SMS++]

- the instances of `data/` are downloaded and extracted by the targets
  `download_sat_<fmt>` and `extract_sat_<fmt>`, written as in every module
  that keeps its instances in the Package Registry, and the marker of the
  extraction carries the format in its name, so that a tree extracted
  before extracts once more; `fetch_sat_data` is now `extract_sat_cnf` and
  `extract_sat_wcnf`, which the unit test builds when it is run, by the
  tests `SATBlock_extract_sat_cnf` and `SATBlock_extract_sat_wcnf` it
  requires as fixtures, and no longer when it is built

### Removed

- `SATSolver::classify()`, together with the method of RelaxationSolver
  it implemented: what a `SATBlockMod` changes is said by its `changes()`

### Fixed

- on Windows, the executables that copy their DLLs next to themselves
  are linked one at a time (a job pool of Ninja), since two copies of the
  same DLL into one directory collided (e.g., with the clang++ of MSYS2)

- with the compilers of MinGW (MSYS2) the target asks whoever links it
  for the symbol that forces the module in, as with MSVC and on macOS:
  the linker imports a DLL only for the symbols asked for, so that a
  program that used none had the module left out and its classes
  missing from the factory

- a change of the weights says that the feasible region shrinks when a
  clause turns hard (weight +INF) and that it grows when one turns soft,
  rather than that only the Objective changes: a reoptimization trusting
  the latter skipped the infeasible part of its frontier, which a clause
  turning soft may make feasible; `chg_weights()` says which of the two
  happen, comparing the old weights with the new ones, and the type alone
  says that both may

- the makefiles of the tests and of the tools build also with g++: they
  take the option that stops at the first error and the one of the
  debugging information, which clang++ and g++ spell differently
  (`-ferror-limit=1` and `-glldb` against `-fmax-errors=1` and `-ggdb`),
  from `SMSppSWERR` and `SMSppSWDBG` of `lib/makefile-OS` of SMS++

- `FindCaDiCaL.cmake` looks for the library first next to the header it
  has found: with 2 versions of CaDiCaL on the system (one of the
  distribution and one built by hand) it took the header of the one and the
  library of the other, and SATBlock did not link
- `SATBlock_USE_CADICAL` and `SATBlock_USE_MINISAT` tell whoever adds the
  module as a subdirectory (the umbrella, and the directories it adds after
  it) whether the SAT solver was found, as they tell whoever finds the
  installed module: they stayed at the value of the option, ON, also when
  `CaDiCaLSATSolver` or `MiniSATSolver` was not built
- `FindCaDiCaL.cmake` also looks for the header in `include/cadical`, where
  the packages of some distributions (e.g., Arch) put it, and then for the
  library in the prefix above that directory: CaDiCaL was not found there

## [0.2.0] - 2026-10-09

### Added

- the string parameters `strCaDiCaLConfig` and `strCaDiCaLOptions` of
  `CaDiCaLSATSolver`, a configuration of CaDiCaL and a list of name=value
  options set each time a SAT solver is made, the latter being "lucky=0"
  by default

- the parameter `intMaxSATHarden` of `SATSolver`, 1 by default: OLL
  hardens the assumptions whose weight is larger than the gap between the
  best solution and the lower bound, giving them to the SAT solver for the
  rest of the `compute()` (a core under them is not relaxed again later)

- only the x of the abstract representation of a `SATBlock` are generated
  when `generate_abstract_variables()` gets (directly or as the
  `f_static_variables_Configuration` of the `BlockConfig`) a
  `SimpleConfiguration< int >` of value 1, which is all that fixing them as
  assumptions needs; the clauses added then have no `r`, and the rows and
  the `Objective` cannot be generated (`has_violations()` tells)

- `SATBlock::add_variables()`, which adds variables of cost 0 after the
  existing ones, their x in the dynamic group `"added x"` of the abstract
  representation and in the `Objective`; a `SATSolver` gives each of them
  the next variable of its SAT solver, so that what OLL has made stays

- the parameter `intMaxSATKeepCores` of `SATSolver`: the new SAT solver
  that `intMaxSATRestart` makes keeps the cores that the last `compute()`
  relaxed, and those whose totalizers they are made of, rebuilt in the same
  order, the others being dropped together with their totalizers

- the parameter `intMaxSATWCE` of `SATSolver`: OLL extracts the cores
  weight-aware, the assumptions of the totalizers it makes being left out
  of the SAT solver until the other ones hold together

- the parameter `intMaxSATRestart` of `SATSolver`: a `compute()` starting
  when OLL has given the SAT solver more than that many times as many
  clauses as in the first `compute()` with it makes a new SAT solver

- `SATResidualGraph::eMaxSATIndex`, the rows of `eMaxSAT` with the index of
  the variable over the number of variables, which tells apart the
  variables the cores score the same as the rule of the cores does, and
  which a policy exported with `features` 2 reads

- `smspp_satpart`, which deals the variables of a CNF, WCNF or netCDF
  instance out to groups, the communities of its variable incidence graph
  found by the Louvain method, merged down to the number of `-k` if given,
  with no group above ( 1 + `-b` ) n / k variables if that is given too,
  and writes it as a netCDF `SATBlock` with them

- the variables of a `SATBlock` may be dealt out to groups, part of its
  physical representation (`set_variable_groups()`, `"VariableGroups"` in
  netCDF), which `smspp_satgen` writes in the `.nc4` files, and
  `set_structure()` builds out of them one sub-`SATBlock` per group with,
  in the father, either the clauses linking the groups (`kRelaxation`) or
  the equalities between the copies of the variables a linking clause
  takes into another group and their originals (`kDecomposition`, the
  Lagrangian decomposition); the father keeps the whole instance as its
  physical representation, so that a `SATSolver` solves it as it is,
  writing the solution into the x of the sub-Block (`var()`), and
  `chg_costs()`, `chg_weights()` and `add_clauses()` bring their changes
  into the sub-Block, save those that would change the structure (a
  linking clause of `kRelaxation` turning hard or soft, a linking clause
  added), which throw

- OLL is incremental: the relaxation variables, the totalizers and the cores
  it finds stay with the SAT solver, with the clauses it has learnt, and at
  the beginning of each `compute()` the cores are relaxed again with the
  weights and the costs of now, since a core depends on the hard clauses
  and on the fixed variables in its reason but not on the weights; a
  sequence of close instances, such as the subproblems of a Lagrangian
  decomposition, calls the SAT solver only for what those cores do not say

- `SATBlockChange`, the `Change` fixing or unfixing a set of ColVariable x
  of a `SATBlock`, returning the change that undoes it, and its netCDF form

- `SATSolver` is a `RelaxationSolver`, so that `BranchAndXSolver` enumerates
  on it: with `intMaxIter` OLL stops after that many calls of the SAT
  solver in a node and returns `kOK`, as a relaxation does, its lower bound
  (of the cores found so far) and best solution being what the enumeration
  reads, and `branch()` fixes the unfixed x that is in
  the most assumptions of the cores found, the child with the value of the
  best solution first, so that a dive follows that solution; the fixings
  are assumptions, whose cores the nodes below reuse

- `SATBranchRule`, a rule choosing the variable `SATSolver::branch()` fixes,
  made by name out of a factory of its own, and the parameters
  `strBranchRule` and `strBranchRuleFile` of `SATSolver`, which ask it
  first, the rule of the cores deciding if it has nothing to say

- `SATBlockML`, a library built only if Torch is found, with
  `GQSATBranchRule` ("GQSAT"), which chooses by the Q-values of a policy
  learned by Graph-Q-SAT (such as its variant with graph attention),
  read as a TorchScript module, on the graph Graph-Q-SAT makes of the
  residual formula of the node

- `SATResidualGraph`, the graph of the residual formula of a node, with the
  rows of Graph-Q-SAT or, with `eMaxSAT`, also the best solution, the
  scores of the cores and the costs of the variables and the weights of the
  clauses, which `GQSATBranchRule` builds as the integer attribute
  "features" of its module says; `SATSolver::get_best_solution()` and
  `SATSolver::core_scores()` tell what the SATSolver knows of the node, and
  `SATBranchRule::choose()` is given the SATSolver

### Changed

- the clauses of a `SATBlock` are stored as a single vector of literals
  and the index where each clause starts (`SATBlock::Clauses`), which takes
  a fraction of the memory of a vector per clause: `get_clauses()` returns
  them, the i-th one being a `std::span` of its literals

- a clause turned from soft to hard is given to the SAT solver on top of
  those it has, and only one turned from hard to soft makes the clauses be
  given again from scratch

### Fixed

- `SATBlock::is_feasible( true )` also checks, when the `r` have been
  generated, that each soft clause the x violate has its `r` at 1, as the
  row of the clause requires: a `Solution` read before soft clauses were
  added (their new `r` at 0) was taken as feasible, so that a
  `LagBFunction` kept its linearization and `LagrangianDualSolver` stopped
  in `kLowPrecision` below the dual optimum after `add_clauses()`

- `SATSolver::get_ub()` after `kStopTime` gave +INF, while the value of the
  best solution found is what it documents

- the data archives are extracted by `cmake -E tar`, which also works with
  the tar of macOS, where the option `--warning=no-unknown-keyword` of GNU
  tar stopped the build

## [0.1.0] - 2026-09-28

### Added

- initial module skeleton generated from ModuleTemplate

- `SATBlock`, the :Block of the satisfiability problems: the number of the
  variables and the clauses as its physical representation, read from the
  DIMACS CNF format (comments, clauses over several lines, the '%' ending the
  SATLIB instances) and written back to it, a literal repeated in a clause
  kept once and a tautology kept as it is; the netCDF format; the MILP
  formulation as its abstract representation, i.e., a binary `ColVariable`
  per variable, a binary `ColVariable` per clause that is 1 if the clause is
  violated (fixed to 0 for the hard ones), a `FRowConstraint` per clause and
  the weight of the violated soft clauses as the `FRealObjective`, so that
  the :MILPSolver and the decompositions work on it as they are;
  `is_feasible()` and a `ColVariableSolution`

- `SATSolver`, the base of the Solver of a `SATBlock` through an incremental
  SAT solver, reading the physical representation: the fixed variables are
  assumptions and `is_failed()`
  tells which of them are in the reason of an unsatisfiable answer,
  `dblMaxTime` stops the SAT solver, and the clauses are given again only
  after a Modification that changes them; `CaDiCaLSATSolver` and
  `MiniSATSolver`, the ones for CaDiCaL and MiniSat, each built only if
  its SAT solver is found

- a compatibility shim for the packaged MiniSat, whose
  `minisat/core/SolverTypes.h` declares `mkLit()` as a friend with a default
  argument that the recent compilers reject: at configure time a private
  copy of the header, with the default argument moved to the definition,
  shadows the system one, a no-op on an already-patched MiniSat

- the SATLIB instances in `data/cnf`, with the scripts that compress and
  upload them as the other modules do; the test checks that the uniform
  random families and the aim ones are satisfiable or not as their name says

- 42 instances of the exact weighted track of the MaxSAT Evaluation 2024 in
  `data/wcnf`, one per family, with their optimum, which the test checks OLL
  against; the two archives `cnf.tgz` and `wcnf.tgz` are downloaded from the
  Package Registry under the version `DATA_VERSION`, and extracted once per
  version

- the weighted partial MaxSAT in `SATBlock`: a weight per clause, +INF for
  the hard ones, read from the WCNF formats (the one up to 2021 with its top
  weight and the one from 2022 on) and written back to the latter, and in
  netCDF; `is_feasible()` looks at the hard clauses and
  `get_violated_weight()` at the soft ones

- the physical Modification of `SATBlock`: `chg_weights()` on a Range or a
  Subset, fixing or unfixing the variable of the clauses that turn hard or
  soft and changing the Objective, and `add_clauses()`, whose variables and
  rows join dynamic groups and the Objective, with
  `SATBlockMod`, `SATBlockRngdMod` and `SATBlockSbstMod`

- `SATSolver` gives the SAT solver the hard clauses only, the clauses added
  on top of those it has, and reports as upper bound the weight of the soft
  clauses its solution violates; with `intMaxSAT` = 1 it solves the weighted
  MaxSAT by the core-guided algorithm OLL, with incremental totalizers and
  the assumptions stratified by weight, each core trimmed and minimized
  (`intMaxSATTrim`, `intMaxSATMinBudget`), the best solution found being kept
  when the time limit stops it, the test checking it against the
  enumeration on random instances

- the costs of the variables in `SATBlock`, paid when a variable is true,
  which is what the Lagrangian term of a decomposition becomes: in the
  physical representation, in netCDF (`Costs`), in the WCNF written (as unit
  soft clauses, the constant of the negative ones in a comment) and in the
  Objective, after the terms of the clauses; `chg_costs()` on a Range or a
  Subset, with the `SATBlockMod` of type `eChgCost`, and
  `get_objective_value()`; a change of the coefficients of the Objective,
  such as the one a `LagBFunction` makes, is brought into the costs and the
  weights by `add_Modification()`. OLL makes of each cost a unit soft
  clause, and the bounds of `SATSolver` count the costs

- the SAT solvers are found by `cmake/FindCaDiCaL.cmake` and
  `cmake/FindMiniSat.cmake`, which define imported targets and are installed
  with the package configuration, and chosen by the options
  `SATBlock_USE_CADICAL` and `SATBlock_USE_MINISAT`; the configuration of an
  installed SATBlock finds again the SAT solvers it was built with, and the
  makefile builds `SATSolver` and, through `extlib`, the wrapper of each SAT
  solver that is there, with the same shim of MiniSat

- `smspp_satgen`, the generator of random weighted partial MaxSAT instances
  made of groups of variables with their own hard and soft clauses, bound by
  a tunable fraction of hard linking clauses, possibly with a planted
  assignment that makes the hard clauses satisfiable, written as WCNF or as a
  netCDF `SATBlock`; the same seed gives the same instance with any compiler

[Unreleased]: https://gitlab.com/smspp/satblock/-/compare/0.4.0...develop
[0.4.0]: https://gitlab.com/smspp/satblock/-/compare/0.3.1...0.4.0
[0.3.1]: https://gitlab.com/smspp/satblock/-/compare/0.3.0...0.3.1
[0.3.0]: https://gitlab.com/smspp/satblock/-/compare/0.2.0...0.3.0
[0.2.0]: https://gitlab.com/smspp/satblock/-/compare/0.1.0...0.2.0
[0.1.0]: https://gitlab.com/smspp/satblock/-/tags/0.1.0
