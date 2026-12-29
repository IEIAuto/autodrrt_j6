# OE Command and Config Notes

Use this reference when the task needs concrete J6 OpenExplorer commands, YAML fields, or artifact expectations.

## Environment Checks

```bash
command -v hb_compile
hb_compile --help | head
python3 - <<'PY'
import horizon_tc_ui
print("horizon_tc_ui OK")
PY
```

If the container has `hb_verifier`, it can be used for additional compatibility checks. Many local samples use:

```bash
hb_compile --model model.onnx --march nash-e
```

Use the target architecture from the project sample or board requirement, commonly `nash-e` or `nash-m`.

## Minimal hb_compile YAML Shape

```yaml
model_parameters:
  onnx_model: "./model.onnx"
  march: "nash-e"
  working_dir: "model_output"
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

Common `calibration_type` values are `default`, `mix`, `kl`, `max`, `load`, and `skip`. Start with `default` for a real baseline. Try `mix`, `kl`, or `max` only after the baseline metric is measured.

## Input Contract Checklist

For every model, align these fields with the user's preprocessing:

- `input_type_train`: original model training input type, such as `rgb`, `bgr`, `yuv444`, `gray`, or `featuremap`.
- `input_type_rt`: board/runtime input type, commonly `nv12` for camera-style deployment.
- `input_layout_train`: the model's original layout, commonly `NCHW` or `NHWC`.
- `input_shape`: set explicitly when ONNX has dynamic or ambiguous shape.
- `norm_type`, `mean_value`, `scale_value`: leave empty/no-op if the `.npy` calibration tensor already includes normalization.
- `cal_data_dir`: point to generated calibration tensors or images in the layout/type expected by the YAML.

For multiple inputs, follow the project sample convention. Do not guess semicolon ordering; read `input_name` and inspect ONNX input order.

## Compile and Log Pattern

```bash
mkdir -p ptq_runs/int8_default
cp ptq_config.yaml ptq_runs/int8_default/config.yaml
hb_compile --config ptq_runs/int8_default/config.yaml \
  2>&1 | tee ptq_runs/int8_default/compile.log
```

After compile, locate:

- generated model files such as `.hbm`, `.bc`, or `.bin`, depending on OE version and config
- calibrated or quantized ONNX artifacts
- `*_node_info.csv` for sensitivity analysis
- compile logs with unsupported op, shape, or quantization warnings

## Sensitivity Loop Hook

When `j6_quant_loop.py` is available, use a loop YAML shaped like:

```yaml
base_config: /path/to/base_config.yaml
run_root: /path/to/quant_loop_runs
model_prefix: model_640x640_nv12

compile:
  skip: false
  command: 'hb_compile --config "{config}"'

sensitivity:
  node_info: /path/to/model_node_info.csv
  score: quantized_cosine
  topk: [3, 5, 10]
  qtype: int16
  inherit_base_quant_config: true
  exclude_int16: true
  exclude_abbreviated: true
  include_ops: []
  exclude_ops: []

eval:
  command: ''
  metric_json: '{run_dir}/eval.json'
  metric_key: map50_95
  higher_is_better: true
```

Fill `eval.command` whenever possible so `summary.csv` contains real accuracy metrics, not just compile status.
