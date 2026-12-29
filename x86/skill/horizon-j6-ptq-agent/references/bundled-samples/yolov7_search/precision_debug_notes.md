# Precision Debug Notes (YOLOv7)

## Setup

- Calibration set: first 200 samples from `calibration_data_rgb_f32`.
- Sensitivity data: 20 samples reshaped to `NCHW` under `debug_precision/calibration_data_nchw20/images`.
- Calibrated model: `model_output/yolov7_640x640_nv12_calibrated_model.onnx`.
- Metrics: `cosine-similarity` and `mse`.

## Sensitivity Highlights

### Node Sensitivity Top

1. `/model.2/conv/Conv` (`cos=0.9970946`, `mse=0.2965840`)
2. `/model.3/conv/Conv` (`cos=0.9971923`, `mse=0.2835078`)
3. `/model.1/conv/Conv` (`cos=0.9976501`, `mse=0.1995538`)
4. `/model.0/act/LeakyRelu` (`cos=0.9982407`, `mse=0.1464509`)
5. `/model.1/act/LeakyRelu` (`cos=0.9986539`, `mse=0.1015878`)

### Activation Sensitivity Top

1. `/model.1/act/LeakyRelu_output_0_HzCalibration` (`cos=0.9971457`)
2. `/model.0/act/LeakyRelu_output_0_HzCalibration` (`cos=0.9976897`)
3. `/model.0/conv/Conv_output_0_HzCalibration` (`cos=0.9982407`)
4. `/model.1/conv/Conv_output_0_HzCalibration` (`cos=0.9986539`)
5. `/model.3/act/LeakyRelu_output_0_HzCalibration` (`cos=0.9997282`)

### Weight Sensitivity

Weight sensitivity is not the main issue. The worst weight cosine is still about `0.9999827`.

## INT16 Tuning Results

Summary file: `debug_precision/results/precision_tuning_summary.tsv`.

| Run | mAP50 | mAP50:95 | Preds | Output Quant Cosine |
| --- | ---: | ---: | ---: | ---: |
| origin_float | 0.978087 | 0.746127 | 14224 | N/A |
| baseline_int8 | 0.974487 | 0.698503 | 15966 | 0.996525 |
| kl_random200 | 0.961541 | 0.708841 | 15599 | 0.997609 |
| kl_activation_top3_int16 | 0.961541 | 0.708894 | 15657 | 0.997380 |
| kl_activation_top5_int16 | 0.961541 | 0.707457 | 15676 | 0.997720 |
| kl_activation_top10_int16 | 0.961443 | 0.704474 | 15371 | 0.997740 |
| kl_node_top3_int16 | 0.961541 | 0.708649 | 15609 | 0.997759 |
| kl_node_top5_int16 | 0.961541 | 0.708352 | 15505 | 0.997759 |
| kl_node_top10_int16 | 0.961541 | 0.713163 | 15558 | 0.997468 |
| node_top3_int16 | 0.965348 | 0.685749 | 15967 | 0.996646 |
| node_top5_int16 | 0.977989 | 0.693093 | 16199 | 0.997607 |
| node_top10_int16 | 0.961322 | 0.662332 | 16591 | 0.998177 |
| activation_top2_int16 | 0.965264 | 0.664151 | 16019 | 0.994526 |
| activation_top5_int16 | 0.965708 | 0.673854 | 15925 | 0.996437 |
| all_int16 | 0.965615 | 0.747021 | 14459 | 0.999041 |

## KL Random200 Result

Command:

```bash
./03_build_kl_random200.sh
./05_evaluate_kl_random200.sh
```

Calibration data:

- Source images: 341
- Selected images: random 200
- Random seed: `20260506`
- Directory: `calibration_data_rgb_f32_random200_seed20260506`

Result:

- `mAP50=0.961541`
- `mAP50:95=0.708841`
- `preds=15599`
- output quant cosine: `0.997609`
- `286` quant cosine: `0.998125`
- `298` quant cosine: `0.998134`
- BPU perf: `latency=1211.4 us`, `FPS=825.48`

## Calibration 2x2 Check

Summary file: `calibration_2x2_summary.tsv`.

This isolates calibration algorithm from calibration data selection:

| Calibration | Data | mAP50 | mAP50:95 | Preds | Output Quant Cosine | Latency us |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| default | `calibration_data_rgb_f32` | 0.974487 | 0.698503 | 15966 | 0.996525 | N/A |
| default | `calibration_data_rgb_f32_random200_seed20260506` | 0.977341 | 0.678711 | 15639 | 0.996502 | 1200.9 |
| kl | `calibration_data_rgb_f32` | 0.961541 | 0.709413 | 15578 | 0.997747 | 1211.0 |
| kl | `calibration_data_rgb_f32_random200_seed20260506` | 0.961541 | 0.708841 | 15599 | 0.997609 | 1211.4 |

The random 200-image set is not the reason for the high-IoU improvement:
with `default` calibration it lowers `mAP50:95` from `0.698503` to `0.678711`.
The `kl` algorithm is the main positive factor in this 2x2 check, because `kl`
on the original calibration set reaches `0.709413`, essentially matching
`kl_random200` at `0.708841`.

New artifacts:

- `yolov7_config_default_random200.yaml`
- `yolov7_config_kl_cal200.yaml`
- `03_build_default_random200.sh`
- `03_build_kl_cal200.sh`
- `05_evaluate_default_random200.sh`
- `05_evaluate_kl_cal200.sh`
- `yolov7_eval_default_random200.log`
- `yolov7_eval_kl_cal200.log`

## Conclusion

The full INT16 model is almost tied with the origin float model on `mAP50:95`
(`0.747021` vs `0.746127`), but its AP50 is lower than origin float
(`0.965615` vs `0.978087`) and evaluation is much slower.

The `node_top5_int16` model improves AP50 (`0.977989` vs `0.974487`) but lowers `mAP50:95`
(`0.693093` vs `0.698503`), so it is not a better default when high-IoU localization matters.

Higher compile-time cosine does not guarantee better detection mAP for this model. The `node_top10_int16`
case has the highest output cosine (`0.998177`) but the worst tested `mAP50:95` (`0.662332`).
Full INT16 is the exception in this sweep: it raises both output cosine (`0.999041`) and high-IoU
localization mAP, while trading off AP50 and runtime.

`kl_random200` confirms the same pattern from another angle: output cosine improves over `baseline_int8`
(`0.997609` vs `0.996525`) and `mAP50:95` improves (`0.708841` vs `0.698503`), but `mAP50`
drops from `0.974487` to `0.961541`. It is useful when high-IoU localization is more important than
AP50, but it is not a clear replacement for the default INT8 build if AP50 is the primary deployment metric.

The 2x2 calibration check makes the attribution clearer: changing the data selection to random200 does
not help under `default`; changing the algorithm to `kl` helps on both calibration sets. The likely
precision issue is therefore activation threshold selection under INT8, not a bad calibration subset.

KL-specific sensitivity analysis was run under `debug_precision_kl_random200/`. The top node candidates are
`/model.2/conv/Conv`, `/model.3/conv/Conv`, `/model.64/Concat`, `/model.63/act/LeakyRelu`, and
`/model.65/conv/Conv`. The top activation candidates are `/model.1/act/LeakyRelu_output_0_HzCalibration`,
`/model.64/Concat_output_0_HzCalibration`, and `/model.63/act/LeakyRelu_output_0_HzCalibration`.

The KL mixed-precision sweep was run in `debug_precision_kl_random200/mixed_precision_sweep/`.
Among the tested KL variants, `kl_node_top10_int16` gives the best high-IoU result
(`mAP50:95=0.713163`), but it still keeps AP50 at `0.961541` and increases latency from `1211.4 us`
to `1439.1 us`. This confirms that the KL path can improve localization versus baseline INT8, but
sensitivity-node INT16 alone is not enough to recover the original AP50.
