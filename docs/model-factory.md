# NEXCOMP Model Factory

The Model Factory is a native C++20 subsystem owned by NEXCOMP Core. It is designed to create, train, version, connect and orchestrate models without making Python part of the product runtime.

## Implemented foundation

- `IModel`: common metadata, shape, lifecycle and inference contract.
- `ModelFactoryCore`: in-memory ownership, lookup, duplicate-ID protection and detach/stop.
- `Tensor`: dense row-major CPU tensor with shape validation and checked indexing.
- CPU tensor operations: add, subtract, element-wise multiplication, matrix multiplication, transpose, ReLU and sigmoid.
- Reverse-mode automatic differentiation for add, element-wise multiply, matrix multiply, ReLU, bias broadcasting, softmax and mean-squared error.
- SGD and Adam optimizers.
- `Linear` layer with deterministic Xavier-uniform initialization and trainable weights/biases.
- `MLP` with a ReLU hidden layer and linear output layer.
- `Dataset` and deterministic `DataLoader` with mini-batches and optional seeded shuffling.
- `Trainer` with training/evaluation loops, mini-batch gradient updates and selectable SGD/Adam.
- `ModelRegistry` with immutable semantic versions, MLP reconstruction, and separate `.nxm`, `.nxcfg`, `.nxw` artifacts.
- Binary artifact envelopes with explicit little-endian fields, schema version, payload length, FNV-1a integrity checksum, and bounded deserialization.
- Regression tests check analytical gradients, softmax stability, partial batches and actual loss reduction on a generated dataset.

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

Inputs and targets are rank-2 float tensors: `[samples, features]`. The first MLP implementation is a CPU dense network with one ReLU hidden layer and a linear output. Use the differentiable `softmax()` operation for normalized class probabilities; a dedicated cross-entropy classification objective is a subsequent addition.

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

This is a working CPU training foundation, not yet a complete model-training platform. It does not include data-file readers, validation/test split management, checkpoint persistence, GPU kernels, convolution/recurrent layers, automatic architecture search or Transformer-scale training. Gradients accumulate until `zero_grad()` is called on parameters. Each forward pass builds a new graph; training loops should build a fresh graph each iteration.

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

1. Classification objectives (cross-entropy), accuracy and validation/test splits.
2. Configurable sequential architectures and deeper MLPs.
3. Versioned Model Registry and safe model/dataset serialization.
4. Runtime lifecycle, connectors and model orchestration.
5. CNN, RNN/LSTM and Transformer research prototypes.
6. ONNX/GGUF adapters where a compatible native runtime is available.

Large language-model training requires suitable datasets, memory bandwidth, compute and validation infrastructure. This implementation does not claim otherwise.
