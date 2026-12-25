# NEXCOMP

NEXCOMP is a native C++20 autonomous research and machine-learning platform. Its research domains include programming languages, compilers, runtimes, binary formats (PE/ELF/COFF), operating-system technologies and developer tooling. Python is not part of the product runtime.

## Native foundation

- C++20 executable and CMake build.
- SQLite FTS5 knowledge base with source URLs and timestamps.\n- Persistent versioned memory with confidence/provenance, explicit relations, ranked contextual retrieval and bounded context assembly.
- Windows HTTP transport using WinHTTP.
- HTML text extraction and bounded response reads.
- Interactive console and evidence-grounded local retrieval.
- MSVC toolset compatibility checker.
- Static local MSVC toolchain scanner (toolset versions, Host/Target architectures, compiler/linker utilities, file versions, Windows SDK version directories).
- Bounded web research crawler with same-origin link traversal, robots.txt checks, page/depth limits and SQLite FTS5 indexing; deterministic knowledge extraction with source provenance, exact-text corroboration, simple negation conflict detection, fenced-code capture and provenance-backed training candidates; a research-to-model autonomous learning loop with dataset-builder boundary and publication verification; curated official-source catalogs and GitHub repository discovery with relevance/trust ranking; plus the curated MSVC research workflow.
- Language Knowledge: a native C++20 catalog of 12 language profiles covering paradigms, type systems, memory and execution models, extensions and core constructs; bounded acquisition of official documentation into the evidence-backed SQLite knowledge base.
- Model Factory: common model interface, model lifecycle/ownership, CPU tensors, reverse-mode autograd, SGD/Adam, Linear and MLP layers, stable Softmax, datasets, mini-batch loading, native training/evaluation, versioned model artifacts, runtime connectors and validated linear model pipelines, registry-backed automatic capability-gap discovery, and autonomous MLP/Sequential creation with held-out quality gates.
- Model Factory design and implementation roadmap: [docs/model-factory.md](docs/model-factory.md).

## Build (Windows, without Visual Studio IDE)

Requirements: MSVC Build Tools, Windows SDK, CMake 3.24+, Ninja, and vcpkg.

    $env:VCPKG_ROOT = "D:\DevTools\vcpkg"
    & "$env:VCPKG_ROOT\vcpkg.exe" install
    cmd /c '"D:\DevTools\VS2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 && cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=D:/DevTools/vcpkg/scripts/buildsystems/vcpkg.cmake'
    cmd /c '"D:\DevTools\VS2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 && cmake --build build-ninja'
    cmd /c '"D:\DevTools\VS2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 && ctest --test-dir build-ninja --output-on-failure'

Run every MSVC/Ninja build or test command inside the VsDevCmd environment. Visual Studio IDE is not required.

## Research workflow

Start the console:

    .\build-ninja\nexcomp.exe console

Then run:

    research msvc

Or start the research pass directly:

    .\build-ninja\nexcomp.exe research msvc

Natural-language console triggers are also accepted:

    изучи MSVC
    study MSVC
    research MSVC

Use source discovery to find topic-relevant official documentation and GitHub repositories, then optionally crawl the candidates:

    .\build-ninja\nexcomp.exe discover compiler
    .\build-ninja\nexcomp.exe research discover msvc

The current MSVC research pass uses a curated list of official Microsoft sources covering compiler/toolset versions, release notes, binary compatibility, compiler options, command-line syntax, linker inputs, /GL, /LTCG, /Bv, DUMPBIN, LIB, MASM, resource compilation, PE format, CRT and the C++ standard library. It includes the latest stable and preview release notes available when the source list is updated.

After research, query the indexed corpus:

    .\build-ninja\nexcomp.exe extract
    .\build-ninja\nexcomp.exe ask "MSVC versions from 2015 to the latest release"
    .\build-ninja\nexcomp.exe ask "How do cl.exe, link.exe and lib.exe work?"
    .\build-ninja\nexcomp.exe ask "Explain /GL and /LTCG compatibility"
    .\build-ninja\nexcomp.exe sources
    .\build-ninja\nexcomp.exe stats

Database: %USERPROFILE%\.nexcomp\knowledge.db; override with NEXCOMP_DB.

## Current limitations

Web crawling is deliberately bounded to same-origin links and obeys a basic robots.txt policy; source discovery now combines curated primary-source catalogs with GitHub repository Search; it is still not a general-purpose web search engine. The current extraction pass is deterministic and heuristic: it selects sentence-shaped statements using lexical patterns, groups exact normalized text, detects only simple explicit negation pairs, and retains document URL/title/timestamp provenance in the report. Corroboration means matching text from at least two distinct hosts, not proof of semantic truth. Confidence is a transparent heuristic, not a calibrated probability. Code examples are captured from fenced blocks. Training candidates are generated in memory only from corroborated, non-conflicting statements; they are not yet persisted, semantically reviewed, or used to train model weights. Knowledge ingestion is not model-weight training. Web pages are untrusted input and are indexed as text only; NEXCOMP never executes downloaded content or bypasses access controls.


## Stage 14 — Autonomous Learning Loop

`AutonomousLearningLoop` connects the bounded web researcher, knowledge extractor, model capability discovery, domain-specific dataset preparation and the existing quality-gated model creator.

The loop:
1. Checks whether the requested capability is already present in the model registry and avoids duplicate work when it is.
2. Runs bounded research against the supplied seed URLs (or an injected deterministic research provider).
3. Extracts claims and retains provenance; only corroborated, non-conflicting examples are passed onward.
4. Invokes a domain-specific dataset builder. This boundary is intentional: turning technical prose into numeric features and trustworthy labels is task-specific and must not be guessed by the generic loop.
5. Trains with the existing native MLP/Sequential trainer and publishes only when the held-out quality gate passes.
6. Re-runs registry discovery to verify the published capability.

The public API is in `nexcomp/research/learning_loop.hpp`. A caller supplies `LearningGoal` and a `DatasetBuilder`; the latter receives only provenance-backed `TrainingExample` objects and returns an optional native `Dataset`. Research can also be injected for offline tests.

This is an autonomous orchestration loop, not yet autonomous semantic labeling or general LLM self-training. It does not invent labels, convert arbitrary text into embeddings, train Transformers, or silently modify NEXCOMP source code. The current extractor's lexical and exact-text limitations still apply.


## Stage 15 — Autonomous Source Discovery

`SourceDiscoveryEngine` combines a curated catalog of primary documentation/specifications with GitHub's public repository Search API. Results include URL, title, description, domain, source kind, lexical relevance, trust heuristic and repository star count. Candidates are deduplicated, HTTP(S)-validated, ranked and capped before they can be handed to the bounded crawler.

Supported curated topics include MSVC, C++, compilers, Python, Rust, PE32, ELF, operating systems and WebAssembly. GitHub Search can contribute additional repositories for arbitrary topics. Network access is read-only; discovered repositories and pages are never executed.

Commands:
- `nexcomp discover <topic>` — list ranked candidates.
- `nexcomp research discover <topic>` — discover candidates and pass them to the bounded crawler.

The ranking is a heuristic, not a truth score. GitHub Search availability is subject to unauthenticated API rate limits. This stage discovers source locations; it does not yet crawl GitHub trees, clone repositories, resolve citations inside source code, or verify semantic correctness. The crawler's redirect and private-network hardening remains a separate security task.


## Stage 16 — Autonomous Repository Analysis

`RepositoryAnalyzer` inspects public GitHub repositories without cloning or executing their contents. It reads repository metadata and the recursive Git tree, then produces a bounded structural inventory:

- directory and file inventory with source/header/documentation/specification/build-manifest classification;
- language counts, likely entry points and build manifests;
- bounded source/header downloads for static include-reference extraction and local include resolution;
- explicit limits for tree entries, source-file count, per-file size and aggregate downloaded bytes.

Run it with:

    .\build-ninja\nexcomp.exe analyze-repo owner/name

The console accepts the same `analyze-repo owner/name` command. This stage is static repository reconnaissance, not a full compiler-grade parser: include resolution is currently heuristic, language detection is extension-based, and source text is never executed. GitHub API rate limits and repository visibility still apply.


## Stage 17 — Deep Source Code Analysis

Repository analysis now feeds bounded source files into the native C++20 `SourceCodeAnalyzer`. The report includes discovered functions and their declaration/definition status, classes, interfaces, structs, enums, namespaces/modules, call references, and references to known types. The initial lexical recognizer handles common C-family syntax and basic Python, Rust and Go declarations. No downloaded code is compiled or executed.

The existing `analyze-repo owner/name` command now prints symbol and call inventories in addition to file, language and include relationships. This is a bounded static-analysis foundation, not a compiler front end: templates, macros, overload resolution, scopes, dynamic dispatch, full caller attribution and semantic type resolution are not yet implemented. Counts and unresolved-call estimates are heuristic and must not be treated as proof of defects.


## Stage 18 — Dependency Graph & Architecture Intelligence

Repository analysis now builds a bounded dependency graph from resolved include relationships and statically resolved call/type references. It reports file-level incoming/outgoing dependencies, normalized degree centrality, strongly connected components (dependency cycles), high-coupling hotspots, entry-point flags and inferred architectural layers (implementation, public API, tests, documentation, tooling, build system and other).

The graph is evidence-linked to file paths and source line numbers where available. Unresolved include and symbol references are counted separately. Graph construction is capped at 4,096 files and 16,384 edges; the report marks partial results when a cap is reached. Cycle detection uses strongly connected components, not a compiler-grade semantic dependency model. Call and type edges depend on the lexical symbol inventory from Stage 17, so overloads, macros, dynamic dispatch and ambiguous names can produce incomplete or approximate relationships.

Run the architecture analysis through the existing command:

    .\build-ninja\nexcomp.exe analyze-repo owner/name

The command prints architecture layers, dependency cycles, hotspots and graph edges alongside the existing repository and symbol inventories.


## Stage 19 — Semantic Architecture Analysis

Repository analysis now applies a second pass over the dependency graph and symbol inventory. It reports:
- configurable forbidden layer dependencies (default rules reject public API → implementation/tests and implementation → tests);
- public API dependencies on files classified outside known layers;
- duplicate symbol definitions across files;
- declaration/definition signature mismatches;
- severity, rule identifier, primary/related file and source line where available.

The default checks are conservative static heuristics. The analyzer does not perform compiler-grade overload resolution, namespace resolution, macro expansion, ABI verification or whole-program type checking. Duplicate-definition and signature findings can therefore require manual review. Findings are bounded (default 1,000) and do not execute repository code.

The existing command prints the semantic findings after the dependency graph:

    .\build-ninja\nexcomp.exe analyze-repo owner/name


## Stage 20 — Deep Semantic Code Intelligence

The repository analysis pipeline now performs a code-level diagnostics pass over extracted symbols and call references:
- CODE001: call target absent from the analyzed symbol set;
- CODE002: call target has definitions in multiple files (potential ambiguity);
- CODE003: declaration has no matching definition in the analyzed source set;
- CODE004: declarations with the same kind/name have different lexical signatures.

Findings include severity, rule ID, file, line and symbol. The default cap is 2,000 issues. This is static, bounded, evidence-based analysis; it does not execute downloaded code or claim compiler-grade overload, namespace, template, macro or link resolution. A target absent from the bounded downloaded subset may exist elsewhere in the repository, so unresolved/missing-definition findings are leads for further inspection, not proof of a defect.


## Stage 21 — Cross-Language Intelligence

Repository analysis now builds cross-language symbol candidates from the bounded source inventory. It normalizes identifier spelling (for example, `parse_json` and `parseJson`) and maps compatible declaration kinds into language-neutral categories (callable, class, record, contract, enumeration, module and type). Candidates retain each variant's language, file, signature and line.

The pass is conservative: a matching name and compatible kind are evidence for a possible correspondence, not proof that two symbols have the same behavior or semantics. It does not yet perform AST-based semantic matching, type equivalence, translation or code generation. Output is bounded and integrated into `analyze-repo owner/name`.


## Stage 22 — Language Knowledge Acquisition

The native language catalog currently contains C, C++, C#, Java, Python, Rust, Go, JavaScript, TypeScript, Kotlin, Swift and Zig. Each profile records aliases, paradigm, type-system model, memory model, execution model, common source extensions, core language constructs and official documentation seeds.

List the catalog and acquire bounded official documentation:

    .\build-ninja\nexcomp.exe languages
    .\build-ninja\nexcomp.exe study-language cpp
    .\build-ninja\nexcomp.exe study-language rust

The acquisition path reuses the bounded same-origin web crawler and stores retrieved pages with source URLs and timestamps in the SQLite knowledge base. The built-in profile is curated baseline metadata, not a claim that every language specification detail has already been learned. Retrieved pages remain untrusted source material; corroboration and semantic validation are separate steps.

## Stage 23 — Semantic Language Understanding

The native C++20 `SemanticLanguageEngine` analyzes curated language profiles and compares languages across programming paradigm, type system, memory model, execution model and recognized construct categories. Reports preserve the profile descriptions and explicitly mark the comparison as heuristic; category overlap is not proof of equivalent behavior, and textual profile differences are not runtime measurements.

Commands:

    .\\build-ninja\\nexcomp.exe analyze-language cpp
    .\\build-ninja\\nexcomp.exe compare-languages rust go
    .\\build-ninja\\nexcomp.exe compare-languages cpp rust

This stage does not parse arbitrary source into compiler-grade ASTs or infer semantics from documentation automatically. It establishes a structured comparison layer over the Stage 22 catalog; later stages can replace curated facts with extracted, validated, provenance-linked knowledge.



## Stage 25 — Persistent Knowledge Core

`PersistentMemory` adds a separate durable memory store at `%USERPROFILE%\\.nexcomp\\knowledge.db.memory.db` (or `NEXCOMP_DB` plus `.memory.db`). It stores typed entries with stable keys, confidence, source provenance, timestamps and immutable content revisions. SQLite transactions protect revision writes; unchanged content is skipped. FTS5 provides local full-text recall, and explicit typed links connect entries into a small knowledge graph. The API validates field sizes and confidence bounds, uses SQLite foreign keys, and caps query results.

CLI:
- `nexcomp memory add <kind> <key> <content>` — persist an entry.
- `nexcomp memory search <query>` — full-text retrieval.
- `nexcomp memory list` — list recent entries.
- `nexcomp memory relate <from-key> <relation> <to-key>` — link two entries.
- `nexcomp memory stats` — show entry count and content bytes.

This is persistent structured memory, not yet autonomous semantic consolidation, contradiction resolution, embeddings, or an LLM memory system. Search uses SQLite FTS5 query syntax; stored content remains evidence-bearing data rather than guaranteed truth.

## Stage 24 — Autonomous Language Learning

The native `AutonomousLanguageLearningEngine` processes indexed documentation for a selected language and extracts candidate facts into four dimensions: syntax, type systems, memory management and execution models. Each fact retains document IDs, source URLs, titles and fetch timestamps.

Run the complete pass after acquiring documentation:

    .\\build-ninja\\nexcomp.exe study-language rust
    .\\build-ninja\\nexcomp.exe learn-language rust

The validator only marks a fact corroborated when the same normalized sentence occurs on at least two distinct source hosts. Other candidates remain explicitly unverified. Knowledge revisions and their provenance are stored in a separate SQLite database alongside the main knowledge database (suffix `.language-versions.db`); repeated learning passes create immutable numbered revisions.

This is a deterministic documentation-learning pipeline, not full natural-language understanding. Category detection is keyword-based and exact-text corroboration does not establish truth or semantic equivalence. It does not synthesize missing facts, generate compiler-grade grammars, or train model weights. Retrieved documentation remains untrusted input and is never executed.

## Stage 26 — Knowledge Retrieval & Contextual Memory

The native `KnowledgeRetriever` turns persistent memories into a bounded context package for downstream reasoning workflows:

- gathers lexical candidates from the persistent FTS5 index;
- ranks content, key, kind and source matches, then adjusts the heuristic score using stored confidence and an exact-phrase bonus;
- expands a bounded number of explicit memory-graph neighbors and optional prior-context keys;
- deduplicates, sorts and caps the result by item count and total context bytes;
- retains each memory's confidence, version, source and graph-expansion provenance.

Run:

    .\build-ninja\nexcomp.exe memory context "C++ RAII resource lifetime"

The retrieval score is a deterministic ranking heuristic, not a calibrated probability or true semantic understanding. Related memories are included because an explicit graph edge connects them; they are not presented as independently matching facts. No external LLM or Python runtime is used.

## Stage 27 — Knowledge Graph & Relationship Intelligence

The native `KnowledgeGraphAnalyzer` inspects explicit relationships stored in persistent memory. It reports bounded node/edge sets, relation-type frequencies, connected components, isolated memories, directed-cycle back-edges, node degree and normalized degree centrality, plus a ranked hotspot list. Duplicate keys that make an edge endpoint ambiguous are excluded from graph resolution and reported.

Run:

    .\build-ninja\nexcomp.exe memory graph

Edges remain explicit stored assertions; graph structure does not prove semantic correctness. Cycle reporting counts DFS back-edges, not strongly connected components. Analysis is deterministic and bounded by configurable node/edge limits. No Python or external LLM is used.

## Stage 28 — Knowledge Graph Intelligence

The native C++20 `KnowledgeGraphIntelligence` adds bounded navigation and grouping over explicit persistent-memory relationships:

- `memory path <from-key> <to-key>` — breadth-first shortest path over relationships treated as undirected links; prints each memory's version and confidence.
- `memory communities` — groups memories into connected components and reports each group's node and internal-edge counts.
- Both operations reuse the graph analyzer's node/edge caps, preserve partial-result diagnostics and reject ambiguous duplicate keys for path endpoints.

These are structural graph operations, not semantic inference. A path means that explicit links connect the memories; it does not establish that their contents are true or that the relation has a particular causal meaning. Communities are connected components, not statistically inferred clusters. No Python or external LLM is used.

## Stage 29 — Autonomous Training Data Engineering

The native C++20 `TextDatasetBuilder` turns caller-labeled, provenance-backed text samples into dense numeric datasets for the model factory:

- Deterministic token and adjacent-token hashing into a configurable fixed-width feature vector.
- L2 normalization for each sample, stable label-to-class-index mapping, and repeatable output.
- Quality filters for confidence, empty content/labels, missing provenance, duplicate samples, per-class sample minimums, and maximum dataset size.
- Explicit rejection diagnostics when there are not enough eligible classes or samples.
- Target labels are always supplied by the caller. The builder does not infer labels from arbitrary web text or treat unverified claims as ground truth.

API: `nexcomp::models::TextDatasetBuilder::build(samples, options)`.

This stage builds a safe, reproducible bridge from labeled knowledge to the native training engine. It does not claim that raw prose alone can provide valid supervised labels; later stages can automate training orchestration once a trustworthy labeling policy and evaluation data exist.


## Stage 30 — Autonomous Model Training

The native C++20 `AutonomousTrainingEngine` runs a bounded Cartesian search over model architecture, hidden-layer width, learning rate and optimizer. Every trial is isolated in a temporary registry; failed or losing artifacts are discarded. The engine selects the lowest validation-loss candidate among candidates that pass the quality gate, then publishes only that model into the primary `ModelRegistry`. The test partition is reserved for final reporting and is not used to rank candidates.

API: `nexcomp::models::AutonomousTrainingEngine::train(request, dataset, search_space)`.

The search space has an explicit trial cap (hard maximum 256). Inputs and hyperparameters are validated. A failed search publishes nothing. This is bounded hyperparameter search over the existing MLP/Sequential CPU trainer, not unrestricted architecture synthesis, GPU training or Transformer/LLM training. Dataset labels and provenance remain caller responsibilities.


## Stage 31 — Model Evaluation & Benchmarking

The native C++20 `ModelBenchmarkEngine` evaluates immutable registered MLP and Sequential versions against the same caller-supplied holdout dataset:

- Classification: cross-entropy loss and accuracy.
- Regression: mean-squared error.
- Version comparison: bounded scan of a model ID's registered versions, with best-version selection by lowest loss (accuracy breaks classification ties).
- Reports include architecture, version, sample count, validity and diagnostics. Invalid metrics and load/evaluation failures are counted rather than silently selected.

API: `nexcomp::models::ModelBenchmarkEngine::evaluate(...)` and `compare_versions(...)`.

The evaluator never trains or modifies a model. The holdout dataset must be kept separate from training and hyperparameter selection by the caller; benchmark results are only meaningful when every compared version receives the same representative data. This is a deterministic metric runner, not a statistical significance test or an automated production-promotion policy.


## Stage 32 — Autonomous Model Factory Evolution

The native C++20 `ModelEvolutionEngine` performs bounded multi-generation model search. The first generation uses the caller-provided search space; subsequent generations derive new architecture, hidden-width, learning-rate and optimizer candidates from the best prior generation's validation result.

- Each generation runs through the existing isolated `AutonomousTrainingEngine`; only its quality-gated winner is published as an immutable model version.
- Search adapts around the previous winner (neighboring widths and learning rates, the winning optimizer and its alternative, plus the other supported architecture).
- A separate caller-supplied holdout dataset is evaluated once, after evolution; it is not used to steer generations.
- Optional TSV history persists generation parameters, validation metrics, publication state and diagnostics.
- Hard bounds: at most 8 generations, 64 trials per generation and 256 trials total.

API: `nexcomp::models::ModelEvolutionEngine::evolve(...)`.

This is adaptive hyperparameter/architecture selection over the existing MLP and Sequential CPU models. It does not synthesize arbitrary layer graphs, train Transformers/LLMs, acquire labels, or modify NEXCOMP source code. Holdout data must remain independent of training and validation.


## Stage 33 — Autonomous Research Planner

The native C++20 `AutonomousResearchPlanner` builds bounded, dependency-ordered research plans from an objective and the current knowledge state:

- Retrieves relevant persistent memories and indexed documents.
- Discovers candidate official documentation, specifications and GitHub repositories through the existing source-discovery engine.
- Reports explicit gaps when relevant memory, indexed documents or candidate sources are missing, and flags the need for experimental evidence and independent corroboration.
- Produces prioritized steps for scoping, recall, source inspection, gap analysis, source discovery/acquisition, claim extraction, evidence validation, experiment design, consolidation and reassessment.
- Optionally persists plan steps in `PersistentMemory`, preserving the objective, rationale, query, priority and dependency links.

CLI:

    .\build-ninja\nexcomp.exe research plan "compiler optimization and code generation"

The planner is bounded (maximum 32 steps, 64 candidate sources and 100 memory results). Source ranking remains heuristic. Planning does not itself fetch candidate pages, establish truth, execute downloaded code, or run experiments; those are execution and validation responsibilities for later stages.


## Stage 34 — Hypothesis Engine

The native C++20 `HypothesisEngine` turns an autonomous research plan into a bounded, prioritized set of falsifiable research propositions:

- Derives provisional hypotheses from identified knowledge gaps, indexed documents and discovered candidate sources without inventing domain facts.
- Each hypothesis includes a rationale, a concrete test method, an expected observable result, a stable identifier and a priority score.
- Records supporting, refuting or neutral evidence with source provenance and confidence.
- Tracks each hypothesis as proposed, supported, refuted or inconclusive. A status changes only after evidence-weight thresholds are met; conflicting evidence remains inconclusive.
- Persists hypotheses and evidence in `PersistentMemory` and links evidence records to the hypothesis.

Run:

    .\build-ninja\nexcomp.exe research hypotheses "C++ compiler optimization"

API: `nexcomp::research::HypothesisEngine::generate(...)` and `add_evidence(...)`.

The engine does not authenticate sources, prove claims from lexical similarity, or run experiments itself. Evidence polarity and confidence are supplied by the research/experiment workflow and remain auditable inputs, not independently verified truth.


## Stage 35 — Experiment Engine

The native C++20 `ExperimentEngine` connects reproducible experiment definitions to hypotheses and persistent evidence. Each definition records its procedure, acceptance criteria and explicit inputs; the engine fingerprints those inputs, bounds run count and captured output, records runner environment, exit code, duration and diagnostics, and links every run to its target hypothesis.

Execution is deliberately opt-in: callers must inject a trusted `ExperimentRunner`. NEXCOMP does not launch a shell, execute downloaded repositories, or silently run arbitrary commands. A runner receives the configured duration budget and is responsible for cancellation; the engine marks an over-budget result as timed out and does not convert it into evidence. Completed observations that meet or fail the stated acceptance criteria are recorded as supporting or refuting evidence. Failed and timed-out runs remain in memory as experiment records but do not affect hypothesis status.

The CLI can inspect persisted runs:

    .\\build-ninja\\nexcomp.exe research experiments

This stage supplies the safe execution boundary and evidence lifecycle. It does not yet provide built-in compiler, benchmark, or language-specific runners; those are supplied by later research integrations.


## Stage 36 — Research Intelligence

The native C++20 `ResearchIntelligence` synthesizes an auditable overview from persisted hypotheses and evidence records. It reports hypothesis status distribution, supporting/refuting/neutral evidence totals, mixed-polarity hypotheses, and recurring terms found across distinct evidence records. It produces next-step recommendations for missing evidence, unresolved conflicts, proposed hypotheses, refuted claims and reuse of supported conclusions.

Run:

    .\\build-ninja\\nexcomp.exe research intelligence
    .\\build-ninja\\nexcomp.exe research intelligence "compiler optimization"

The report is persisted as a `research_insight` record and linked to the hypotheses it summarizes. The current synthesis is deterministic and lexical: recurring terms are co-occurrences, not semantic or causal discoveries. It does not authenticate sources, independently verify claims, or upgrade evidence confidence. All conclusions remain traceable to the underlying persistent records.


## Stage 37 — Self-Monitoring Engine

The native C++20 `SelfMonitoringEngine` performs a bounded audit of NEXCOMP's persistent memory:
- Counts inspected records, distinct record kinds and stored relationships.
- Identifies empty records and entries below a configurable confidence threshold.
- Detects relationship endpoints absent from the inspected record window.
- Reports the number of stored research plans, hypotheses, experiment runs and synthesized insights.
- Produces severity-tagged findings and concrete follow-up recommendations.
- Optionally persists an auditable monitoring snapshot in persistent memory.

Run:

    .\\build-ninja\\nexcomp.exe self-monitor

The inspection is read-only apart from its optional report record. It does not monitor Windows processes, CPU/GPU telemetry, live model execution, network availability or source-code integrity. An endpoint missing from a bounded record window is reported as potentially orphaned, not automatically deleted or repaired. The engine never mutates application data during inspection.


## Stage 38 — Autonomous Planning Engine

The native C++20 `AutonomousPlanningEngine` builds bounded, dependency-ordered task plans from persistent system state:
- Inspects current memory health and counts persisted hypotheses, experiment runs and research syntheses.
- Derives follow-up tasks for low-confidence knowledge, proposed/inconclusive hypotheses, missing experiments and research consolidation.
- Accepts an explicit objective or derives a default improvement objective from current state.
- Assigns normalized priorities, stable task IDs, dependency edges and external-access annotations.
- Persists plans and individual tasks in SQLite with `contains_task`, `depends_on` and `supersedes` relationships.
- Supports replanning from a prior persisted plan while preserving its objective and linking the new plan to the previous one.

CLI:

    .\\build-ninja\\nexcomp.exe autoplan
    .\\build-ninja\\nexcomp.exe autoplan "Improve compiler optimization research"

The planner records intentions only. It does not execute tasks, launch processes, download or run code, modify source files, or mark tasks complete. Priorities and task selection are deterministic heuristics based on observable memory state, not a learned policy.


## Stage 39 — Guarded Self-Improvement Engine

The native C++20 `SelfImprovementEngine` identifies measurable improvement opportunities from persistent system state and records proposals:
- Inspects memory health, low-confidence knowledge, research hypotheses and experiment history.
- Produces bounded, prioritized improvement candidates with rationale and evidence requirements.
- Evaluates a candidate against an unchanged baseline using finite normalized scores, a minimum sample count, minimum relative gain and maximum permitted regression.
- Records accepted, rejected or inconclusive evaluations with provenance in SQLite.
- Requires persisted evidence by default; insufficient samples or missing evidence remain inconclusive.
- Never changes source code, model weights, configuration or production state. Promotion is a separate explicit operation and is not implemented by this stage.

CLI:

    .\\build-ninja\\nexcomp.exe improve
    .\\build-ninja\\nexcomp.exe improve "Improve compiler optimization quality"

Evaluation API: `SelfImprovementEngine::evaluate` and `record_evaluation`. Scores are normalized to [0,1] with higher values representing better outcomes; callers must supply comparable baseline/candidate measurements and the evidence record.


## Stage 40 — NEXCOMP 1.0: Autonomous Runtime

The native C++20 autonomous runtime coordinates one bounded local cycle:
1. Inspect persistent memory and system integrity.
2. Generate a state-aware, dependency-ordered plan.
3. Identify and persist measurable self-improvement proposals.
4. Synthesize persisted hypotheses, evidence and recurring research patterns.
5. Persist an auditable cycle report and prioritized follow-up actions.

CLI:

    .\\build-ninja\\nexcomp.exe autonomous
    .\\build-ninja\\nexcomp.exe autonomous "Improve compiler optimization research"

The runtime is intentionally a coordinator, not an unrestricted agent. It does not implicitly crawl the internet, launch shell commands, execute downloaded code, run arbitrary experiments, alter source files, rewrite model weights, or deploy model versions. Those actions require explicit bounded workflows and independently validated evidence. Research synthesis is heuristic and does not authenticate source claims.

The first 1.0 milestone is a persistent, inspectable autonomous planning and evaluation loop. Full autonomous execution, unrestricted self-training and automatic production promotion are not claimed.
