# PTQ Search Workflow

PTQ is a parameter search problem. Do not treat `hb_compile --config ...` as the whole task. Use measured loops like the local YOLOv7 and Yolo11 RDK examples.

## What Runs Automatically

When this skill is invoked for a concrete model, Codex should run commands in the workspace or container. The skill provides the search policy and helper scripts; Codex still needs model paths, preprocessing, postprocessing, data, and evaluation commands from the task.

The normal execution loop is:

```text
inspect -> float baseline -> INT8 baseline -> search matrix -> evaluate -> select best -> report
```

If no evaluation command exists, build one first. Compile-only search can rank compile success and static performance, but cannot choose an accuracy-best model.

## Search Dimensions

Use these dimensions in staged order.

### 1. Calibration Data Search

Search sample count and sampling strategy before blaming quantization:

```text
sample_count: 64 for smoke, then 100/200/500/800/1200 when data allows
sample_mode: random with fixed seed; stratified when labels/classes are available
seed: record it in run dir and summary
```

The Yolo11 RDK example `07_sweep_calibration_parallel.sh` runs:

```text
100, 200, 500, 800, 1200 samples
fixed seed
parallel compile/eval
summary CSV/JSON with bbox and segm metrics
```

Use the same shape for other models: one run directory per sample count, each with calibration data, config, compile log, eval log, metric JSON, and summary row.

### 2. Calibration Method Search

After preprocessing and eval are stable, test:

```text
default
kl
max
mix if supported and useful for the model/task
```

For `max`, sweep `max_percentile` only after a max baseline looks promising. Use a small set first:

```text
0.99999, 0.99996, 0.9999, 0.9995
```

Keep method and sample count separate in run names:

```text
default_random200
kl_random200
kl_cal200
max_p99996_random200
```

### 3. Precision Search

Use precision search only after the INT8 baseline loss is measured.

Start with the generated `*_node_info.csv`:

```text
quantized_cosine: lower is more sensitive
cosine_drop: larger drop is more sensitive
```

Then test small topK:

```text
top3_int16
top5_int16
top10_int16
```

For harder YOLO-like models, also use the YOLOv7-style segment search:

```text
split ordered quantizable nodes into 5 segments
set one segment at a time to INT16
compile and evaluate each segment
combine the promising segments or nodes
```

This is useful when topK node sensitivity is noisy or when head/backbone regions behave differently.

### 4. Postprocess and Metric Search

Do not tune thresholds before confirming float-vs-quant consistency. Once consistency is known, sweep evaluation thresholds as a separate postprocess search:

```text
conf_thres
iou_thres
mask_thres
max_det
strides/output decode settings
```

The Yolo11 RDK example keeps `conf_thres`, `iou_thres`, `mask_thres`, and `max_det` explicit in the map evaluation scripts and writes metric JSON for each run.

## Run Directory Contract

Every candidate should have:

```text
run_name/
  config.yaml
  quant_config.json            # when applicable
  calibration_manifest.json    # or selected file list
  hb_compile.log
  model_output/
  eval.log
  metric.json                  # or metric CSV
```

The sweep root should have:

```text
summary.csv or summary.tsv
summary.json
best/ or best_config.yaml      # optional but useful
```

Use `scripts/select_ptq_best.py` to select a best row from a CSV/TSV summary when available.

## Selection Rule

Pick the final model by:

1. Highest required accuracy metric, such as `segm_map50_95`, `bbox_map50_95`, `map5095`, or task-specific score.
2. If metrics are within tolerance, prefer lower latency or higher FPS.
3. If still tied, prefer fewer INT16 nodes and simpler calibration.
4. If the best model still misses the target, report the remaining loss and the next search dimension to try.

Do not say a model is best unless it has an evaluation metric.

## When to Stop

Stop the search when one of these is true:

- The model meets the user's accuracy threshold and performance target.
- More INT16 nodes improve accuracy but violate latency/model-size constraints.
- Calibration sample/method sweeps plateau.
- Float baseline or postprocess mismatch explains the issue better than quantization.
- The same compile/eval failure repeats across three reasonable variants.

## Reference Examples

Read these bundled examples:

```text
references/bundled-samples/yolo11_rdk/07_sweep_calibration_parallel.sh
references/bundled-samples/yolo11_rdk/06_map_eval_all.sh
references/bundled-samples/yolov7_search/segment_precision_sweep.py
references/bundled-samples/yolov7_search/run_mixed_precision_sweep.py
```

Use full local paths when the latest logs or generated `node_info.csv` are needed.
