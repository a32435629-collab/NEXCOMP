# NEXCOMP Model Factory

The Model Factory is a native C++20 subsystem owned by NEXCOMP Core. It is designed to create, train, version, connect and orchestrate models without making Python part of the product runtime.

## Implemented foundation

- `IModel`: common metadata, shape, lifecycle and inference contract.
- `ModelFactoryCore`: in-memory ownership, lookup, duplicate-ID protection and detach/stop.
- `Tensor`: dense row-major CPU tensor with shape validation and checked indexing.
- CPU tensor operations: add, subtract, element-wise multiplication, matrix multiplication, transpose, ReLU and sigmoid.
- Reverse-mode automatic differentiation through a dynamically recorded computation graph.
- Gradient propagation for add, element-wise multiply, matrix multiply, ReLU and mean-squared error.
- SGD and Adam optimizers with parameter-shape validation.
- Deterministic regression tests include analytical gradient checks and learning a one-variable linear function.

## Current limitations

This slice is a CPU training foundation, not yet a complete model-training platform. It does not include batched dataset loaders, serialization, GPU kernels, automatic architecture search, or Transformer-scale training. Gradients accumulate until `zero_grad()` is called on parameters. Each forward pass builds a new graph; training loops should build a fresh graph each iteration.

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

Every backend is adapted to `nexcomp::models::IModel`. The first API uses dense float tensors and explicit input/output shapes. Runtime adapters must validate model inputs and report errors; they must not silently reshape incompatible data.

## Artifact formats

- `.nxm`: model manifest/package descriptor.
- `.nxd`: dataset container.
- `.nxw`: tensor weights.
- `.nxcfg`: architecture and training configuration.
- `.nxpack`: distributable package containing a model and required metadata.

Formats will use explicit magic bytes, schema versions, bounded lengths and checksums. Deserialization must validate all lengths before allocation. Downloaded model artifacts are untrusted input.

## Next implementation stages

1. Dense and batched neural-network layers (Linear, activation, Softmax).
2. Sequential/MLP architecture builder and training API.
3. Dataset abstraction, batching, validation and evaluation metrics.
4. Model Registry and versioned artifact serialization.
5. Runtime lifecycle, connectors and orchestration.
6. CNN, RNN/LSTM and Transformer research prototypes.
7. ONNX/GGUF adapters where a compatible native runtime is available.

Large language-model training requires suitable datasets, memory bandwidth, compute and validation infrastructure. This implementation does not claim otherwise.
