# Bundled Reference Files

This skill carries a curated subset of the user's Horizon J6 OpenExplorer 3.0.31 docs and samples. Use these bundled files first so the skill remains useful even if the full workspace paths move.

The complete `guide/ptq` documentation is also copied and indexed:

```text
references/ptq-docs-index.md
references/ptq-docs-full/
references/ptq-docs-text/
```

Start with `ptq-docs-index.md` for full PTQ documentation coverage. Use the curated files below when you need the most common pages and sample scripts quickly.

The copied HTML pages are compiled documentation snapshots. Search them with `rg` and open only the matching page/region when possible:

```bash
rg -n --max-columns 240 --max-columns-preview \
  "calibration_type|quant_config|max_percentile|hb_verifier|一致性|int16" \
  "$SKILL_DIR/references/bundled-docs"
```

## Bundled Docs

```text
references/bundled-docs/ptq_quickstart.html
references/bundled-docs/ptq_workflow.html
references/bundled-docs/hb_compile_quant_config.html
references/bundled-docs/accuracy_tune.html
references/bundled-docs/hb_verifier.html
```

Use these for:

- PTQ high-level process and quick-start sequence.
- `hb_compile` config and `quant_config` details.
- Accuracy tuning and consistency debugging.
- `hb_verifier` command and runtime consistency checks.

For supported-op details, performance tuning, or less common troubleshooting, use `local-oe-resources.md` to find the full local documentation page.

## Bundled YOLOv7 Detection Sample

```text
references/bundled-samples/yolov7_detection/01_check.sh
references/bundled-samples/yolov7_detection/02_preprocess.sh
references/bundled-samples/yolov7_detection/03_build.sh
references/bundled-samples/yolov7_detection/04_inference.sh
references/bundled-samples/yolov7_detection/05_evaluate.sh
references/bundled-samples/yolov7_detection/preprocess.py
references/bundled-samples/yolov7_detection/postprocess.py
references/bundled-samples/yolov7_detection/yolov7_eval.py
references/bundled-samples/yolov7_detection/yolov7_config.yaml
references/bundled-samples/yolov7_detection/yolov7_config_kl_random200.yaml
references/bundled-samples/yolov7_detection/yolov7_config_sensitivity_top5_int16.yaml
references/bundled-samples/yolov7_detection/quant_config_int8_sensitivity_top5_int16.json
```

Use this sample when the user's model is YOLO-like detection or when adapting the active `infer_simple_yolo.py` workflow into OE PTQ evaluation.

## Bundled YOLOv7 Search Examples

```text
references/bundled-samples/yolov7_search/segment_precision_sweep.py
references/bundled-samples/yolov7_search/segment_combo_sweep.py
references/bundled-samples/yolov7_search/segment05_custom_sweep.py
references/bundled-samples/yolov7_search/run_mixed_precision_sweep.py
references/bundled-samples/yolov7_search/precision_debug_notes.md
references/bundled-samples/yolov7_search/README.md
```

Use these as examples of actual PTQ search behavior: split the graph into quantizable segments, test INT16 groups, run topK activation/node sensitivity variants, and summarize mAP/FPS/cosine results.

## Bundled Yolo11 RDK Search Examples

```text
references/bundled-samples/yolo11_rdk/06_map_eval_all.sh
references/bundled-samples/yolo11_rdk/07_sweep_calibration_parallel.sh
references/bundled-samples/yolo11_rdk/yolo11_map_eval.py
references/bundled-samples/yolo11_rdk/yolo11_config_sensitivity_top5_int16.yaml
references/bundled-samples/yolo11_rdk/quant_config_int8_sensitivity_top5_int16.json
references/bundled-samples/yolo11_rdk/sweep_summary_seed20260422.csv
references/bundled-samples/yolo11_rdk/map_eval_summary.json
```

Use these as examples of calibration sample-count search, PT/float/quant metric comparison, confidence threshold evaluation, and map summary generation.

## Bundled Common Detection Runtime

```text
references/bundled-samples/common_detection/det_inference.py
references/bundled-samples/common_detection/det_evaluate.py
```

Use these files to understand the OE sample runtime pattern, HBRuntime invocation, input layout selection, and detection metric flow.

## Bundled Common Tools

```text
references/bundled-samples/common_tools/transformer.py
references/bundled-samples/common_tools/random_sample_file.py
references/bundled-samples/common_tools/j6_quant_loop_example.yaml
```

Use `transformer.py` as the reference for sample preprocessing transforms. Use `random_sample_file.py` for OE's original random sampling style. Use `j6_quant_loop_example.yaml` when constructing sensitivity-guided INT16 sweeps.

## When to Use Full Local Paths

Use the full local documentation and sample roots from `local-oe-resources.md` when:

- A copied snapshot lacks the section needed for an error message.
- The model family is not YOLO/detection.
- The exact local experiment directory contains logs, generated `*_node_info.csv`, metrics, or quant configs that are more recent than the bundled copy.
- You need supported-op tables, performance tuning pages, or board-side deployment docs.
