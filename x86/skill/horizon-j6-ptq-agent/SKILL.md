---
name: horizon-j6-ptq-agent
description: Use this skill when running or designing an end-to-end Horizon Robotics J6 OpenExplorer 3.0.31 PTQ workflow in the j6_oe_gpu container from user-provided ONNX models, preprocessing/postprocessing code, calibration or evaluation data, local OE documentation, sample projects, or existing hb_compile configs. It covers ONNX/operator checks, calibration sampling and npy generation, hb_compile config creation, compile, inference, evaluation, float-vs-quant consistency analysis, calibration-method tuning, quantization sensitivity analysis, INT16 node sweeps, and selecting a final model with strong accuracy and performance.
---

# Horizon J6 PTQ Agent

## Operating Rules

Work inside the container named by `J6_OE_CONTAINER` when set, otherwise use `j6_oe_gpu` unless the user explicitly targets another environment. Treat the user's ONNX model, preprocessing code, postprocessing code, labels, metrics, and existing OE sample layout as the source of truth.

Keep each experiment reproducible. Put generated configs, logs, calibration manifests, model outputs, metrics, and final reports under a new run directory such as `ptq_runs/<name>` or the user's existing experiment directory. Do not overwrite a known-good model or config.

Prefer measured decisions over generic advice. Establish a float baseline, build an INT8 baseline, evaluate it, then tune only when the measured gap justifies it. When accuracy and performance conflict, produce a comparison table and choose the candidate that best satisfies the user's target.

If the task is specifically about `j6_quant_loop.py`, `node_info.csv`, topK INT16 sweeps, or interpreting `sensitivity_rank.csv` / `summary.csv`, use the user's provided script or the `j6_quant_loop.py` from `OE_SAMPLE_ROOT` when it exists. If no such script is available, run a compact sweep using this skill's bundled search examples and generated `quant_config.json` files.

## How This Skill Runs

This skill is not a standalone daemon. It is loaded by Codex when the user invokes `$horizon-j6-ptq-agent` or asks for J6 OE PTQ work. Once loaded, Codex should execute the workflow by reading the user's artifacts, running helper scripts and OE commands, and iterating through a measured parameter search.

The expected run shape is:

1. Inspect artifacts and nearest bundled/local sample.
2. Build a float baseline and an INT8 baseline.
3. Run a small search matrix, not a single compile.
4. Evaluate every candidate with the same metric.
5. Select the best candidate by metric, latency/FPS, model size, and quant-config simplicity.

Read `references/ptq-search-workflow.md` before starting any serious PTQ tuning task. It captures the concrete search pattern from the local YOLOv7 and Yolo11 RDK examples.

## Local Knowledge Sources

The skill includes a curated subset of OE 3.0.31 documentation and sample code. Use bundled references first, then use optional external roots only when deeper context is needed.

Bundled references:

- `references/ptq-docs-index.md`: generated index for the complete copied `guide/ptq` documentation.
- `references/ptq-docs-full/`: complete copied HTML snapshot of `/guide/ptq`.
- `references/ptq-docs-text/`: extracted plain-text copy of all `/guide/ptq` pages for fast search.
- `references/bundled-references.md`: index of copied docs and sample files.
- `references/bundled-docs/`: selected OE HTML documentation snapshots.
- `references/bundled-samples/`: selected YOLOv7, detection, and common-tool sample files.
- `references/ptq-search-workflow.md`: PTQ parameter search strategy based on local YOLOv7/Yolo11 runs.

Optional external roots for expanded lookup:

- Documentation root: set `OE_DOC_ROOT` to the compiled OpenExplorer documentation root.
- Sample root: set `OE_SAMPLE_ROOT` to `samples/ai_toolchain/horizon_model_convert_sample`.

Read `references/ptq-docs-index.md` first when looking up OE PTQ concepts, tools, YAML fields, calibration, evaluation, troubleshooting, or accuracy tuning. Use `references/bundled-references.md` and `references/local-oe-resources.md` when choosing which sample to inspect. Use `scripts/find_oe_samples.py` to locate nearest sample projects from the full local sample root:

```bash
python3 "$SKILL_DIR/scripts/find_oe_samples.py" \
  --root "$OE_SAMPLE_ROOT" \
  --task detection \
  --name yolo
```

For custom YOLOv7/Yolo11 work, first inspect the user's provided project. If `OE_SAMPLE_ROOT` is configured, also check nearby samples such as `04_detection/12_yolov7`, `07_segmentation/07_yolo11_yc`, and `07_segmentation/08_yolo11_rdk` when they exist.

## Input Discovery

Before changing files or launching long compiles, inspect:

- ONNX path, input names, shapes, dtypes, opset, dynamic axes, and unsupported-looking ops.
- Preprocess code: resize, padding, color order, layout, dtype, normalization, range, and whether OE handles mean/scale in `input_parameters`.
- Postprocess and evaluation code: output tensor order, NMS/argmax/decode, metric name, label format, and confidence thresholds.
- Calibration/evaluation data: image count, labels, scene diversity, class balance, resolution, and whether data is already preprocessed as `.npy`.
- Existing `hb_compile` YAML, shell scripts, quant configs, logs, `*_node_info.csv`, and prior metric reports.
- The closest OE sample's `01_check.sh`, `02_preprocess.sh`, `03_build.sh`, `04_inference.sh`, `05_evaluate.sh`, `preprocess.py`, `postprocess.py`, and `*_config.yaml`.

Ask the user only when the preprocessing contract or evaluation metric cannot be inferred from artifacts.

## End-to-End Workflow

### 1. Environment and Model Check

Confirm the J6 OE tools are visible in the container:

```bash
command -v hb_compile
python3 - <<'PY'
import horizon_tc_ui
print("horizon_tc_ui OK")
PY
```

Check ONNX compatibility early. Prefer the project's existing `01_check.sh` or the nearest sample's check script if present. Otherwise use the installed checker command available in the container:

```bash
hb_compile --model model.onnx --march nash-e
```

Use `nash-e` or `nash-m` according to the target board/sample. If `hb_verifier` exists in this OE image, it may also be used for operator and model verification. Capture logs and list blocking unsupported ops before moving to calibration.

### 2. Calibration Data Generation

Select calibration data that covers real deployment distribution:

- Classification: start with 100 to 300 images, stratified by class when labels exist.
- Detection: start with 200 to 500 images, covering small/large objects, empty scenes, lighting, and scale.
- Segmentation: start with 100 to 300 images, covering mask-heavy and sparse scenes.
- Quick debugging: use 16 to 64 images first, then rerun the best settings with the full sample count.

Use `scripts/make_calibration_data.py` when the user provides a Python preprocessing function that maps an input path to a NumPy array:

```bash
python3 "$SKILL_DIR/scripts/make_calibration_data.py" \
  --input-dir ./images \
  --output-dir ./calibration_data_rgb_f32 \
  --preprocess ./preprocess.py \
  --function preprocess \
  --count 200 \
  --sample random \
  --seed 2026
```

After generation, verify a few `.npy` files: shape, dtype, min/max range, channel order, layout, and whether mean/scale is already baked into the tensor. Do not apply normalization twice: if preprocessing already subtracts mean or scales to `[0, 1]`, reflect that in the OE YAML.

### 3. Baseline Float Evaluation

Run the user-provided evaluation on the original ONNX model before quantization. This baseline proves that preprocessing, postprocessing, labels, and metrics are wired correctly.

Use the same sampled subset for quick comparisons and the full evaluation set for final selection. Save metric JSON or CSV with at least:

```text
model, precision_mode, calibration_type, sample_count, metric_name, metric_value, latency, notes
```

If the float baseline is already wrong, stop quantization tuning and fix preprocess/postprocess first.

### 4. Build INT8 Baseline

Generate or adapt an `hb_compile` YAML using the nearest local sample style. Match task family, input type, layout, normalization, `march`, and calibration method before inventing a new config:

```yaml
model_parameters:
  onnx_model: "./model.onnx"
  march: "nash-e"
  working_dir: "model_output_int8_default"
  output_model_file_prefix: "model_640x640_nv12"

input_parameters:
  input_name: ""
  input_type_rt: "nv12"
  input_type_train: "rgb"
  input_layout_train: "NCHW"
  input_shape: ""
  norm_type: "data_scale"
  mean_value: ""
  scale_value: 0.003921568627451

calibration_parameters:
  cal_data_dir: "./calibration_data_rgb_f32"
  cal_data_type: "float32"
  calibration_type: "default"

compiler_parameters:
  optimize_level: "O2"
```

Compile with:

```bash
hb_compile --config ptq_config.yaml
```

If compile fails, inspect the compile log first. Fix path, input shape, data type/layout, unsupported ops, or YAML schema problems before changing quantization strategy.

### 5. Inference and Evaluation

Evaluate the compiled model using the same preprocessing/postprocessing and the correct runtime input layout. Compare:

- float ONNX metric
- calibrated ONNX metric, if available
- quantized runtime metric
- latency/FPS if available
- model size and generated artifact paths

Do not claim a best model from compile-only results. Accuracy selection requires a real evaluation metric.

### 6. Consistency Analysis

When accuracy drops, isolate where it happens:

1. Confirm identical input sample paths and deterministic preprocessing.
2. Compare preprocessed tensor shape, dtype, layout, min/max, mean/std, and a saved hash.
3. Compare model output tensors before postprocess using cosine similarity, MSE, max absolute error, and per-output summaries.
4. Compare postprocess results separately: decoded boxes/classes/masks before metric aggregation.
5. Separate preprocessing mismatch, output order mismatch, postprocess threshold mismatch, and real quantization loss.

Only start quantization tuning after preprocessing and evaluation consistency are proven.

### 7. Tuning Loop

Run small, controlled sweeps:

- Calibration sample count: e.g. `[100, 200, 500, 800, 1200]` for YOLO-like models when data volume allows.
- Calibration method: `default`, then `mix`, then task-specific `kl` or `max`.
- Calibration count: quick count such as 64, then 200/300/500 according to task.
- `max_percentile`: for `max`, try values near the sample configs such as `0.99999`, `0.99996`, `0.9999`, `0.9995`.
- Input normalization: verify whether `norm_type`, `mean_value`, and `scale_value` duplicate user preprocessing.
- Quant config: use sensitive-node INT16 only after baseline calibration methods are measured.
- Postprocess/eval thresholds: only sweep after float-vs-quant consistency is understood; record them as part of the run key.

For sensitivity-guided INT16 sweeps, prefer a project-provided `j6_quant_loop.py` or the one under `$OE_SAMPLE_ROOT/01_common/tools/` when available. Feed it the baseline config, generated `*_node_info.csv`, topK values like `[3, 5, 10]`, and an evaluation command that writes metric JSON. If the script is unavailable, generate `quant_config.json` variants directly using the bundled YOLOv7/Yolo11 search examples as the pattern.

Use `scripts/select_ptq_best.py` on sweep CSV/TSV outputs when a run produces a summary table.

### 8. Final Selection and Report

Choose the final candidate by metric first, then performance and simplicity:

- If a model meets the user's accuracy threshold, prefer the fastest/smallest model among passing candidates.
- If none meet the threshold, report the best metric achieved and the most likely remaining loss source.
- Avoid excessive INT16: larger topK can improve accuracy but often hurts latency and model size.

Write a concise final report containing:

- Input artifacts and OE environment
- Calibration data sampling method and count
- Configs tested
- Metrics and latency/model-size comparison
- Chosen model path and reason
- Remaining risks, especially preprocessing assumptions or incomplete evaluation coverage

## References

Read `references/ptq-docs-index.md` for the complete copied PTQ documentation map. Read `references/ptq-search-workflow.md` for the parameter-search loop. Read `references/bundled-references.md` for copied sample files, then `references/local-oe-resources.md` to navigate the user's full local OE docs and samples. Read `references/oe-commands.md` for command/config patterns and `references/tuning-playbook.md` for sampling, consistency, and sensitivity decisions.

Use `scripts/make_calibration_data.py --help` for the calibration data helper. Test the script with a tiny subset before generating a large calibration set.
