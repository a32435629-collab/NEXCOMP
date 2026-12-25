# NEXCOMP Model Factory

The Model Factory is a native C++20 subsystem owned by NEXCOMP Core. It is designed to create, train, version, connect and orchestrate models without making Python part of the product runtime.

## Implemented foundation

- `IModel`: common metadata, shape, lifecycle and inference contract.
- `ModelFactoryCore`: in-memory ownership, lookup, duplicate-ID protection and detach/stop.
- `Tensor`: dense row-major CPU tensor with shape validation and checked indexing.
- CPU tensor operations: add, subtract, element-wise multiplication, matrix multiplication, transpose, ReLU and sigmoid.
- Reverse-mode automatic differentiation for add, element-wise multiply, matrix multiply, ReLU, bias broadcasting, softmax, mean-squared error and fused cross-entropy.
- SGD and Adam optimizers.
- `Linear` layer with deterministic Xavier-uniform initialization and trainable weights/biases.
- `MLP` with a ReLU hidden layer and linear output layer.
- `Dataset` and deterministic `DataLoader` with mini-batches and optional seeded shuffling.
- `Trainer` with training/evaluation loops, mini-batch gradient updates and selectable SGD/Adam.
- `ModelRegistry` with immutable semantic versions, MLP reconstruction, and separate `.nxm`, `.nxcfg`, `.nxw` artifacts.
- Binary artifact envelopes with explicit little-endian fields, schema version, payload length, FNV-1a integrity checksum, and bounded deserialization.
- Classification: numerically stable fused softmax cross-entropy with logits gradients, integer class-index validation, accuracy, validation metrics, early stopping and best-weight restoration.
- `split_dataset()` creates deterministic, non-overlapping train/validation/test partitions from a seed.
- Regression and classification tests cover analytical gradients, extreme logits, partial batches, deterministic splitting, and learning on generated datasets.

## Example API

```cpp
using namespace nexcomp::models;

Dataset dataset(inputs, targets);
MLP model(input_features, hidden_features, output_features, seed);

TrainingOptions options;
options.epochs = 500;
options.batch_size = 32;
options.learning_rate = 0.001F;
options.optimizer = OptimizerKind::Adam;

Trainer trainer;
const TrainingResult result = trainer.fit(model, dataset, options);
```

Inputs and targets are rank-2 float tensors: `[samples, features]`. The first MLP implementation is a CPU dense network with one ReLU hidden layer and a linear output. For classification, the model emits raw logits. `cross_entropy_loss()` combines stable log-softmax and negative log-likelihood in one differentiable operation; labels are integer class indices stored as `[samples, 1]` float values. Do not apply softmax before this loss.

## Classification API

```cpp
const auto parts = split_dataset(dataset, 0.70F, 0.15F, 0.15F, 42);

TrainingOptions options;
options.epochs = 200;
options.batch_size = 32;
options.learning_rate = 0.001F;
options.early_stopping_patience = 15;
options.min_delta = 1.0e-4F;

Trainer trainer;
const auto result = trainer.fit_classifier(model, parts.train, parts.validation, options);
const float test_accuracy = trainer.accuracy(model, parts.test);
```

`fit_classifier()` monitors validation cross-entropy, stops after the configured patience, and restores the best validation checkpoint in memory. The test partition is not used during training or early stopping.

## Configurable Model Builder API

```cpp
using namespace nexcomp::models;

ModelBuilder builder(128, 42);
builder.add_dense(256, ActivationKind::ReLU)
       .add_dense(128, ActivationKind::Tanh)
       .add_dense(64, ActivationKind::ReLU)
       .add_dense(12, ActivationKind::None); // raw class logits

SequentialModel model = builder.build();

TrainingOptions options;
options.epochs = 200;
options.batch_size = 32;
options.learning_rate = 0.001F;

Trainer trainer;
const auto result = trainer.fit_classifier(model, train, validation, options);
```

Each `add_dense()` call appends a trainable dense layer and its activation. `build()` rejects empty or invalid architectures. Dense parameters are initialized deterministically from the builder seed and layer index. `SequentialModel` exposes all weights and biases through `TrainableModel`, so the existing autograd engine, SGD/Adam optimizers, regression trainer and classification trainer can operate on it without architecture-specific code. For cross-entropy classification, leave the final layer activation as `ActivationKind::None` so the loss receives raw logits.

Supported activations:
- `None`: identity / raw output.
- `ReLU`: rectified linear unit.
- `Sigmoid`: numerically stable logistic activation.
- `Tanh`: hyperbolic tangent.
- `Softmax`: normalized class probabilities (not to be combined with the fused cross-entropy loss).
## Model Registry API

```cpp
ModelRegistry registry("models");
ModelMetadata metadata;
metadata.id = "code_model";
metadata.name = "Code Model";
metadata.task = "code-analysis";
metadata.architecture = "MLP";

MLP model(128, 64, 16);
registry.save_mlp(metadata, model); // writes version 0.1.0

auto restored = registry.load_mlp("code_model", "0.1.0");
```

Versions are immutable: publish changed weights under a new semantic version. The registry stores each version in `<root>/<id>/<major.minor.patch>/`. The manifest, architecture configuration and weights are separate artifacts. Deserialization rejects invalid magic, unsupported schema versions, incorrect lengths, checksum failures, oversized tensors, mismatched shapes and unsafe path components.

## Current limitations

This is a working CPU training foundation, not yet a complete model-training platform. It does not yet include data-file readers, persistent training checkpoints, GPU kernels, convolution/recurrent layers, automatic architecture search or Transformer-scale training. Gradients accumulate until `zero_grad()` is called on parameters. Each forward pass builds a new graph; training loops should build a fresh graph each iteration.

## Model Factory components

| Component | Responsibility |
|---|---|
| Model Builder | Construct and validate architecture graphs |
| Tensor Engine | Tensor storage, kernels, gradients and CPU/GPU backends |
| Training Engine | Dataset pipelines, loss functions, optimizers and evaluation |
| Model Registry | Metadata, immutable versions and artifact storage |
| Model Runtime | Load, execute, stop and unload models |
| Model Connector | Native and external runtime adapters |
| Model Orchestrator | Compose multiple models into task pipelines |
| Auto Model Discovery | Detect capability gaps and propose candidate models |

## Native model contract

Every backend is adapted to `nexcomp::models::IModel`. The current training API uses dense float tensors and explicit input/output shapes. Runtime adapters must validate model inputs and report errors; they must not silently reshape incompatible data.

## Artifact formats

- `.nxm`: model manifest/package descriptor.
- `.nxd`: dataset container.
- `.nxw`: tensor weights.
- `.nxcfg`: architecture and training configuration.
- `.nxpack`: distributable package containing a model and required metadata.

Formats will use explicit magic bytes, schema versions, bounded lengths and checksums. Deserialization must validate all lengths before allocation. Downloaded model artifacts are untrusted input.

## Next implementation stages

1. Safe dataset serialization (`.nxd`) and resumable training checkpoints.
2. Runtime lifecycle, connectors and model orchestration.
3. CNN and recurrent (RNN/LSTM) research prototypes.
4. Transformer research prototypes and attention kernels.
5. ONNX/GGUF adapters where a compatible native runtime is available.

Large language-model training requires suitable datasets, memory bandwidth, compute and validation infrastructure. This implementation does not claim otherwise.


## Model Registry — expanded persistence

The registry now persists two native trainable architectures:

- MLP: input, hidden and output dimensions plus all four parameter tensors.
- Sequential: input dimension, ordered dense-layer sizes, activation kinds and every weight/bias tensor.

Both use immutable semantic versions under `<root>/<model-id>/<major.minor.patch>/`. The public catalog API is:

```cpp
registry.save_sequential(metadata, sequential);
auto restored = registry.load_sequential("code_encoder", "1.0.0");
auto ids = registry.model_ids();
auto versions = registry.versions("code_encoder");
auto metadata = registry.read_metadata("code_encoder", "1.0.0");
```

The registry validates model identity, version, architecture, layer count, activation IDs, tensor dimensions and parameter shapes. Every artifact has a magic value, schema version, bounded payload length and FNV-1a checksum. Staging directories prevent partially written versions from appearing as published versions. Existing versions cannot be overwritten.

Release test targets explicitly undefine `NDEBUG`, so C/C++ `assert` checks remain active in Release builds.


## Stage 6 — Model Runtime

`ModelRuntime` loads immutable model versions from `ModelRegistry` and exposes a common inference and lifecycle API for native MLP and Sequential models.

```cpp
ModelRuntime runtime(registry);
runtime.load("code_encoder", "1.0.0"); // Created -> Ready
runtime.start("code_encoder");        // Ready -> Running
Tensor output = runtime.infer("code_encoder", input);
runtime.stop("code_encoder");         // Running -> Stopped
runtime.start("code_encoder");        // Stopped -> Running
runtime.unload("code_encoder");       // releases the loaded instance
```

The runtime also exposes `state()`, `describe()` (metadata and input/output feature shapes) and `loaded_models()`. Inference requires a rank-2 `[batch, features]` tensor with the exact configured feature count. Invalid input is rejected before execution. An exception raised inside the model marks that instance as `Failed`; a failed instance cannot be restarted and must be unloaded.

The initial runtime serializes operations through an internal mutex, making load/start/stop/unload/inference safe against concurrent runtime API calls. This intentionally favors lifecycle correctness over parallel inference throughput; per-model execution scheduling and backend resource management remain future work.

Current native runtime support: MLP and dense Sequential. External ONNX/GGUF backends, GPU execution, batching queues and model-to-model pipelines are not part of this stage.


## Stage 7 — Model Connector

`ModelConnector` is the stable connection facade used by NEXCOMP subsystems. It selects an immutable Registry version, loads and starts it through `ModelRuntime`, and exposes one inference entry point.

```cpp
ModelConnector connector(registry);
const auto connection = connector.connect("code_encoder", "1.0.0");
Tensor result = connector.invoke("code_encoder", input);
const auto status = connector.describe("code_encoder");
connector.disconnect("code_encoder");
```

A connection is keyed by model ID and records the exact semantic version. Duplicate active connections are rejected; multiple different model IDs can be connected simultaneously. If startup fails, the partially loaded runtime instance is unloaded. Disconnect releases the runtime instance. The connector currently uses the native MLP and dense Sequential backends supported by Model Runtime; it does not claim ONNX, GGUF or remote-service compatibility.


## Stage 8 — Model Formats

The registry already stores model manifests (`.nxm`), architecture configuration (`.nxcfg`) and weights (`.nxw`) as separate versioned artifacts. Stage 8 adds the remaining dataset and distribution containers:

- `.nxd`: `DatasetFile::save/load` serializes rank-2 input and target tensors.
- `.nxpack`: `ModelPackage::pack_directory/unpack` packages the three native registry artifacts.

Both containers use an explicit 8-byte magic, schema version, payload length and FNV-1a checksum. Deserialization checks file and tensor bounds before allocation. The package format stores only the fixed artifact names `model.nxm`, `model.nxcfg` and `model.nxw`; it does not accept paths, directories, links or executable payloads. Extraction requires a new destination directory and publishes through a staging directory.

```cpp
DatasetFile::save("training.nxd", dataset);
Dataset restored = DatasetFile::load("training.nxd");

ModelPackage::pack_directory(registry_version_directory, "model.nxpack");
ModelPackage::unpack("model.nxpack", "unpacked_model");
```

The current `.nxpack` is a native NEXCOMP model-artifact container, not a ZIP archive and not an arbitrary plugin installer. Model metadata and architecture are validated again by `ModelRegistry` when a package is placed into a registry version directory.


## Stage 9 — Model Orchestrator

`ModelPipelineBuilder` composes connected native models into a validated linear dataflow pipeline. Each stage records its model ID and configured input/output feature counts. The builder rejects disconnected or non-running models, repeated model IDs, empty pipelines and incompatible adjacent feature dimensions before execution.

`ModelOrchestrator` registers immutable pipeline descriptions, lists/describes/removes them and executes a pipeline by passing each stage's output tensor directly to the next model. Input tensors must be rank-2 with the configured feature count; no implicit reshape or conversion is performed.

This first orchestrator is deliberately linear. Branching DAGs, parallel execution, conditional routing, cross-model tensor transforms and rollback of already completed inference stages are not implemented yet.


## Stage 10 — Auto Model Discovery

`AutoModelDiscovery` inspects the versioned `ModelRegistry` catalog and checks whether a requested capability exists. Requests can constrain task, architecture, input feature count and output feature count. Task and architecture comparisons are case-insensitive; zero feature counts and an empty architecture act as wildcards.

The report contains all matching supported native model versions, their actual input/output dimensions, a satisfaction flag and suggested native architectures. If no match exists, it returns a concrete capability-gap description and recommends creating/training a compatible MLP or Sequential model before publishing it to the registry. Corrupt or unsupported artifacts are not advertised as usable capabilities.

This stage detects gaps; it does not yet synthesize architectures, train a missing model, download datasets or launch research automatically. Those actions require the later model builder/training and autonomous research workflows.


## Stage 11 — Autonomous Model Creation

`AutonomousModelCreator` closes the first model-creation loop using the existing native builder, trainer and registry. A request supplies model metadata, a task, optional architecture/hidden width, training options and quality thresholds. The creator currently chooses MLP for `auto`, or builds a two-dense-layer Sequential network when requested.

The supplied dataset is deterministically split into train, validation and test partitions. Classification tasks (task names containing `classification`) use integer class-index labels, validation-loss early stopping and a held-out test-accuracy gate. Other tasks use regression training with MSE and a held-out test-loss gate. A model is published as a new immutable registry version only when it passes its configured gate; rejected models are returned for inspection but are not registered.

```cpp
ModelCreationRequest request;
request.metadata = {"code_classifier", "Code Classifier", "code-classification", "MLP", 1, 0, 0};
request.minimum_accuracy = 0.90F;
request.training.epochs = 250;

AutonomousModelCreator creator(registry);
auto result = creator.create(request, dataset);
if (result.published) {
    // The versioned model is now available through ModelRegistry.
}
```

This is autonomous architecture selection/building/training/evaluation/publication within a bounded native model family. It still requires caller-supplied labeled data and explicit task metadata. It does not yet research the web, collect/label datasets, invent training targets, run experiments on arbitrary downloaded code, or train Transformer-scale models. Those belong to later research/data-acquisition stages.
