# Local OE 3.0.31 Resources

Use this reference to navigate an optional full Horizon J6 OpenExplorer documentation and sample checkout. Prefer `ptq-docs-index.md` first for the complete copied PTQ docs, then `bundled-references.md` for copied sample snapshots; use external roots only when the bundled subset is not enough.

## Roots

```text
OE_DOC_ROOT=<compiled OpenExplorer documentation root>
OE_SAMPLE_ROOT=<OpenExplorer samples/ai_toolchain/horizon_model_convert_sample root>
```

The documentation is compiled HTML. Use `rg -l` to find relevant pages first, then inspect only those files or open the local doc server if the user wants browser navigation. Avoid opening large single-line HTML files wholesale unless necessary.

## High-Value Documentation Pages

PTQ overview and quick start:

```text
$OE_DOC_ROOT/guide/faststart/ptq_qat_overview.html
$OE_DOC_ROOT/guide/faststart/ptq_quickstart.html
$OE_DOC_ROOT/guide/ptq/ptq_workflow.html
```

PTQ usage flow:

```text
$OE_DOC_ROOT/guide/ptq/ptq_usage/model_prepare.html
$OE_DOC_ROOT/guide/ptq/ptq_usage/check_model.html
$OE_DOC_ROOT/guide/ptq/ptq_usage/prepare_calibration_data.html
$OE_DOC_ROOT/guide/ptq/ptq_usage/quantize_compile.html
$OE_DOC_ROOT/guide/ptq/ptq_usage/performance_evaluation.html
$OE_DOC_ROOT/guide/ptq/ptq_usage/accuracy_evaluation.html
$OE_DOC_ROOT/guide/ptq/ptq_usage/accuracy_tune.html
```

Tool references:

```text
$OE_DOC_ROOT/guide/ptq/ptq_tool/hb_compile/check.html
$OE_DOC_ROOT/guide/ptq/ptq_tool/hb_compile/convert.html
$OE_DOC_ROOT/guide/ptq/ptq_tool/hb_compile/quant_config.html
$OE_DOC_ROOT/guide/ptq/ptq_tool/hb_verifier.html
$OE_DOC_ROOT/guide/ptq/ptq_tool/hbruntime.html
$OE_DOC_ROOT/guide/ptq/ptq_tool/hb_eval_preprocess.html
$OE_DOC_ROOT/guide/ptq/ptq_tool/accuracy_debug.html
```

Appendix and tuning:

```text
$OE_DOC_ROOT/guide/appendix/supported_op_list.html
$OE_DOC_ROOT/guide/ptq/ptq_appendix/normalize_introduction.html
$OE_DOC_ROOT/guide/ptq/ptq_appendix/transformer.html
$OE_DOC_ROOT/guide/tune_content/performance_tune.html
$OE_DOC_ROOT/guide/tune_content/efficient_model_advice.html
$OE_DOC_ROOT/guide/ptq/ptq_faq_troubleshooting/troubleshooting.html
$OE_DOC_ROOT/guide/ptq/ptq_faq_troubleshooting/ptq_faq.html
```

Useful searches:

```bash
rg -l "hb_verifier|一致性|余弦|cosine" "$OE_DOC_ROOT/guide/ptq"
rg -l "calibration_type|quant_config|max_percentile|混合精度|int16" "$OE_DOC_ROOT/guide/ptq"
rg -l "input_type_rt|input_type_train|input_layout_train|norm_type" "$OE_DOC_ROOT/guide/ptq"
rg -l "BPU|latency|FPS|性能" "$OE_DOC_ROOT/guide/ptq" "$OE_DOC_ROOT/guide/tune_content"
```

When showing matches from compiled HTML, add `--max-columns 240 --max-columns-preview` to avoid dumping an entire single-line page.

## Sample Code Layout

Common reusable code:

```text
$OE_SAMPLE_ROOT/01_common/python/data/transformer.py
$OE_SAMPLE_ROOT/01_common/tools/random_sample_file.py
$OE_SAMPLE_ROOT/01_common/tools/j6_quant_loop.py
$OE_SAMPLE_ROOT/01_common/tools/j6_quant_loop_example.yaml
$OE_SAMPLE_ROOT/01_common/tools/README_j6_quant_loop.md
$OE_SAMPLE_ROOT/01_common/tools/samples.json
```

Task-level evaluation and inference:

```text
$OE_SAMPLE_ROOT/03_classification/cls_inference.py
$OE_SAMPLE_ROOT/03_classification/cls_evaluate.py
$OE_SAMPLE_ROOT/04_detection/det_inference.py
$OE_SAMPLE_ROOT/04_detection/det_evaluate.py
$OE_SAMPLE_ROOT/07_segmentation/seg_inference.py
$OE_SAMPLE_ROOT/07_segmentation/seg_evaluate.py
```

Sample project convention:

```text
00_init.sh
01_check.sh
02_preprocess.sh
03_build.sh
04_inference.sh
05_evaluate.sh
preprocess.py
postprocess.py
*_config.yaml
```

Use `scripts/find_oe_samples.py` to list available samples and nearby examples:

```bash
python3 "$SKILL_DIR/scripts/find_oe_samples.py" --root "$OE_SAMPLE_ROOT" --task detection
python3 "$SKILL_DIR/scripts/find_oe_samples.py" --root "$OE_SAMPLE_ROOT" --name yolov7 --json
```

## Model Family Hints

Classification samples live under:

```text
$OE_SAMPLE_ROOT/03_classification
```

Detection samples live under:

```text
$OE_SAMPLE_ROOT/04_detection
```

Segmentation samples live under:

```text
$OE_SAMPLE_ROOT/07_segmentation
```

User-custom or locally tuned samples worth checking for YOLO-style work:

```text
$OE_SAMPLE_ROOT/04_detection/12_yolov7
$OE_SAMPLE_ROOT/07_segmentation/07_yolo11_yc
$OE_SAMPLE_ROOT/07_segmentation/08_yolo11_rdk
```

Treat these custom directories as prior experiment evidence. Read their configs, logs, evaluation scripts, and summaries, but avoid overwriting them unless the user explicitly asks to continue that experiment.

## Workflow Choice

When a user provides only an ONNX and code, find the closest sample by task and architecture, then copy its flow conceptually:

1. Inspect nearest sample's YAML and shell scripts.
2. Align preprocessing and calibration tensor generation.
3. Build a fresh run directory for the user's model.
4. Run check, preprocess, build, inference, and evaluate in that order.
5. Tune using the local docs and `j6_quant_loop.py` only after float and INT8 baselines are measured.
