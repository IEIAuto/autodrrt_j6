#!/usr/bin/env bash

set -euo pipefail

cd "$(dirname "$0")" || exit

seed="${YOLO11_SWEEP_SEED:-20260422}"
sample_list="${YOLO11_SWEEP_SAMPLES:-100,200,500,800,1200}"
parallel_jobs="${YOLO11_SWEEP_PARALLEL:-3}"
gpu_list="${YOLO11_SWEEP_GPU_IDS:-0,1,2}"

cal_src_dir="${YOLO11_CAL_SRC_DIR:-./images/calibration}"
eval_image_dir="${YOLO11_MAP_IMAGE_DIR:-./val/images}"
eval_label_dir="${YOLO11_MAP_LABEL_DIR:-./val/labels}"
max_images="${YOLO11_MAP_MAX_IMAGES:-0}"

base_cfg="${YOLO11_SWEEP_BASE_CFG:-./yolo11_config_sensitivity_top5_int16.yaml}"
quant_cfg="${YOLO11_SWEEP_QUANT_CFG:-./quant_config_int8_sensitivity_top5_int16.json}"

run_root="${YOLO11_SWEEP_RUN_ROOT:-./sweep_runs_seed${seed}}"
mkdir -p "${run_root}"

trim() {
  local s="$1"
  s="${s#"${s%%[![:space:]]*}"}"
  s="${s%"${s##*[![:space:]]}"}"
  echo "${s}"
}

split_csv() {
  local raw="$1"
  local -n out_arr="$2"
  out_arr=()
  local old_ifs="$IFS"
  IFS=','
  read -r -a tmp <<< "${raw}"
  IFS="${old_ifs}"
  local item=""
  for item in "${tmp[@]}"; do
    item="$(trim "${item}")"
    [ -n "${item}" ] && out_arr+=("${item}")
  done
}

declare -a samples=()
declare -a gpus=()
split_csv "${sample_list}" samples
split_csv "${gpu_list}" gpus

if [ "${#samples[@]}" -eq 0 ]; then
  echo "[ERROR] no sample sizes parsed from YOLO11_SWEEP_SAMPLES=${sample_list}" >&2
  exit 1
fi

if [ "${#gpus[@]}" -eq 0 ]; then
  echo "[ERROR] no gpu ids parsed from YOLO11_SWEEP_GPU_IDS=${gpu_list}" >&2
  exit 1
fi

if [ "${parallel_jobs}" -le 0 ]; then
  echo "[ERROR] YOLO11_SWEEP_PARALLEL must be > 0, got ${parallel_jobs}" >&2
  exit 1
fi

if [ ! -d "${cal_src_dir}" ]; then
  echo "[ERROR] calibration source dir not found: ${cal_src_dir}" >&2
  exit 1
fi

if [ ! -f "${base_cfg}" ]; then
  echo "[ERROR] base config not found: ${base_cfg}" >&2
  exit 1
fi

if [ ! -f "${quant_cfg}" ]; then
  echo "[ERROR] quant config not found: ${quant_cfg}" >&2
  exit 1
fi

quant_cfg_abs="$(readlink -f "${quant_cfg}")"

create_cfg() {
  local cfg_in="$1"
  local cfg_out="$2"
  local cal_dir="$3"
  local work_dir="$4"
  local qcfg="$5"

  sed \
    -e "s|^\([[:space:]]*working_dir:\).*|\1 \"${work_dir}\"|" \
    -e "s|^\([[:space:]]*cal_data_dir:\).*|\1 \"${cal_dir}\"|" \
    -e "s|^\([[:space:]]*quant_config:\).*|\1 \"${qcfg}\"|" \
    "${cfg_in}" > "${cfg_out}"
}

run_one() {
  local sample_num="$1"
  local gpu_id="$2"
  local run_dir="${run_root}/n${sample_num}"
  mkdir -p "${run_dir}"
  run_dir="$(readlink -f "${run_dir}")"

  local cal_dir="${run_dir}/calibration_data_rgb_f32"
  local work_dir="${run_dir}/model_output"
  local map_dir="${run_dir}/map_eval"
  local cfg_file="${run_dir}/yolo11_cfg.yaml"
  local quant_model="${work_dir}/yolo11_640x640_nv12_quantized_model.bc"
  local result_json="${run_dir}/map_eval_quant.json"
  local log_file="${run_dir}/run.log"

  mkdir -p "${map_dir}"

  {
    echo "===== run start ====="
    echo "sample_num=${sample_num}"
    echo "seed=${seed}"
    echo "gpu_id=${gpu_id}"
    echo "cal_src_dir=${cal_src_dir}"
    echo "cal_dir=${cal_dir}"
    echo "work_dir=${work_dir}"
    echo "timestamp_start=$(date '+%F %T')"

    export CUDA_VISIBLE_DEVICES="${gpu_id}"
    export YOLO11_CAL_SRC_DIR="${cal_src_dir}"
    export YOLO11_CAL_DST_DIR="${cal_dir}"
    export YOLO11_CAL_SAMPLE_NUM="${sample_num}"
    export YOLO11_CAL_SAMPLE_MODE="random"
    export YOLO11_CAL_RANDOM_SEED="${seed}"
    bash ./02_preprocess.sh

    create_cfg "${base_cfg}" "${cfg_file}" "${cal_dir}" "${work_dir}" "${quant_cfg_abs}"
    hb_compile --config "${cfg_file}" > "${run_dir}/hb_compile.log" 2>&1

    if [ ! -f "${quant_model}" ]; then
      echo "[ERROR] quant model not found: ${quant_model}" >&2
      exit 1
    fi

    python3 ./yolo11_map_eval.py \
      --model "${quant_model}" \
      --backend hb \
      --image_dir "${eval_image_dir}" \
      --label_dir "${eval_label_dir}" \
      --max_images "${max_images}" \
      --conf_thres 0.001 \
      --iou_thres 0.7 \
      --mask_thres 0.5 \
      --max_det 300 \
      --strides 8,16,32 \
      --out_json "${result_json}" \
      > "${run_dir}/map_eval.log" 2>&1

    python3 - <<PY
import json
from pathlib import Path

path = Path("${result_json}")
obj = json.loads(path.read_text(encoding="utf-8"))
line = (
    f'sample=${sample_num}, seed=${seed}, '
    f'bbox_map50_95={obj["bbox"]["map50_95"]:.6f}, '
    f'bbox_map50={obj["bbox"]["map50"]:.6f}, '
    f'segm_map50_95={obj["segm"]["map50_95"]:.6f}, '
    f'segm_map50={obj["segm"]["map50"]:.6f}'
)
print(line)
Path("${run_dir}/status.ok").write_text("ok\n", encoding="utf-8")
PY
    echo "timestamp_end=$(date '+%F %T')"
    echo "===== run done ====="
  } > "${log_file}" 2>&1
}

echo "[INFO] seed=${seed}"
echo "[INFO] samples=${samples[*]}"
echo "[INFO] gpus=${gpus[*]}"
echo "[INFO] parallel_jobs=${parallel_jobs}"
echo "[INFO] run_root=${run_root}"

declare -a pids=()
declare -a pid_meta=()
active_jobs=0
gpu_count="${#gpus[@]}"

for idx in "${!samples[@]}"; do
  sample="${samples[$idx]}"
  gpu="${gpus[$((idx % gpu_count))]}"

  run_one "${sample}" "${gpu}" &
  pid="$!"
  pids+=("${pid}")
  pid_meta+=("${pid}:n${sample}:gpu${gpu}")
  active_jobs=$((active_jobs + 1))

  if [ "${active_jobs}" -ge "${parallel_jobs}" ]; then
    wait -n
    active_jobs=$((active_jobs - 1))
  fi
done

fail=0
for meta in "${pid_meta[@]}"; do
  pid="${meta%%:*}"
  if ! wait "${pid}"; then
    echo "[ERROR] failed: ${meta}" >&2
    fail=1
  fi
done

summary_json="${run_root}/sweep_summary_seed${seed}.json"
summary_csv="${run_root}/sweep_summary_seed${seed}.csv"

python3 - <<PY
import csv
import json
from pathlib import Path

run_root = Path("${run_root}")
seed = int("${seed}")
samples = [int(x) for x in "${sample_list}".split(",") if x.strip()]

rows = []
for n in samples:
    result_path = run_root / f"n{n}" / "map_eval_quant.json"
    if not result_path.exists():
        rows.append({
            "sample_num": n,
            "seed": seed,
            "status": "missing",
            "bbox_map50_95": None,
            "bbox_map50": None,
            "segm_map50_95": None,
            "segm_map50": None,
        })
        continue
    obj = json.loads(result_path.read_text(encoding="utf-8"))
    rows.append({
        "sample_num": n,
        "seed": seed,
        "status": "ok",
        "bbox_map50_95": obj["bbox"]["map50_95"],
        "bbox_map50": obj["bbox"]["map50"],
        "segm_map50_95": obj["segm"]["map50_95"],
        "segm_map50": obj["segm"]["map50"],
    })

summary = {
    "seed": seed,
    "samples": rows,
}
Path("${summary_json}").write_text(
    json.dumps(summary, ensure_ascii=False, indent=2),
    encoding="utf-8",
)

with Path("${summary_csv}").open("w", encoding="utf-8", newline="") as f:
    w = csv.DictWriter(
        f,
        fieldnames=[
            "sample_num",
            "seed",
            "status",
            "bbox_map50_95",
            "bbox_map50",
            "segm_map50_95",
            "segm_map50",
        ],
    )
    w.writeheader()
    for row in rows:
        w.writerow(row)

print("summary_json:", "${summary_json}")
print("summary_csv:", "${summary_csv}")
for row in rows:
    print(row)
PY

if [ "${fail}" -ne 0 ]; then
  echo "[ERROR] one or more runs failed. check logs under ${run_root}" >&2
  exit 1
fi

echo "[INFO] all runs finished successfully."
