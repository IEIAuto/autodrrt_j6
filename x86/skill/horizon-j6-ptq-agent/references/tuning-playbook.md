# PTQ Tuning Playbook

Use this reference when the first INT8 result is inaccurate, unstable, or slower than expected.

## Sampling Strategy

Use a deterministic seed and record the selected file list. Prefer representative coverage over raw count.

- Quick smoke test: 16 to 64 samples.
- Classification baseline: 100 to 300 samples, stratified by label when possible.
- Detection baseline: 200 to 500 samples, include empty scenes, dense scenes, small objects, large objects, day/night, and difficult backgrounds.
- Segmentation baseline: 100 to 300 samples, include sparse and dense masks.

If labels exist, sample per class or per scene bucket. If labels do not exist, use random sampling plus manual review of the manifest.

## Consistency Analysis

Run this order before changing quantization settings:

1. Preprocess consistency: same image path produces identical tensor, shape, dtype, layout, value range, min/max, and channel order.
2. Float baseline: ONNX evaluation reproduces the expected metric.
3. Calibrated model: compare float ONNX vs calibrated ONNX outputs on a fixed subset.
4. Quantized/runtime model: compare calibrated outputs vs runtime outputs before postprocess.
5. Postprocess consistency: compare decoded boxes/classes/masks and thresholds before computing the final metric.

Useful per-output summaries:

```text
shape, dtype, min, max, mean, std, cosine, mse, max_abs_error
```

If raw output similarity is high but final metric drops, focus on postprocess thresholds, output order, coordinate scaling, or NMS. If raw output similarity is low from early layers, focus on calibration and sensitive nodes.

## Calibration Method Decisions

Start with `default`. Use the first full metric as the baseline.

Try `mix` when the model is detection/segmentation or when different output heads have uneven error.

Try `kl` when activations are relatively concentrated and clipping should preserve dense central distribution.

Try `max` when preserving a wide dynamic range is more important, especially for regression-heavy detection heads. Sweep `max_percentile` when supported by the local OE version.

Do not run a large grid first. Use a quick subset to find promising choices, then rerun the best few candidates with the final calibration sample count.

## Quant Config Patterns

Use node-level INT16 only for measured sensitive nodes:

```json
{
  "model_config": {
    "all_node_type": "int8"
  },
  "node_config": {
    "node_name_a": {
      "qtype": "int16"
    },
    "node_name_b": {
      "qtype": "int16"
    }
  }
}
```

Keep topK small first: `3`, `5`, `10`. Larger topK can recover accuracy but often costs latency and model size.

If node names in `node_info.csv` are abbreviated, repair them from the ONNX graph when possible or skip unresolved names. Do not place abbreviated names into `quant_config.json`.

## Iteration Plan

Use a maximum of three focused tuning rounds unless the user explicitly wants a broader search:

```text
round 1: default INT8 baseline + float consistency check
round 2: calibration method/count sweep
round 3: sensitivity-guided topK INT16 sweep
```

Each round should produce a row in a comparison table:

```text
run_name, calibration_type, sample_count, quant_config, metric, latency, model_size, status, notes
```

## Final Model Rule

Choose the model by:

1. Pass the user's minimum accuracy target.
2. Among passing models, choose the best latency or FPS.
3. If latency is tied, choose the smaller and simpler quant config.
4. If no model passes, choose the best metric and explain the remaining bottleneck.

Never call a model "best" when it has not been evaluated with the user's metric.
