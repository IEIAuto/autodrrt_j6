# Copyright (c) 2020 Horizon Robotics.All Rights Reserved.
#
# The material in this file is confidential and contains trade secrets
# of Horizon Robotics Inc. This is proprietary information owned by
# Horizon Robotics Inc. No part of this work may be disclosed,
# reproduced, copied, transmitted, or used in any way for any purpose,
# without the express written permission of Horizon Robotics Inc.

import logging
import multiprocessing
import os
from typing import Iterable

import click
import numpy as np

from horizon_tc_ui import HB_ONNXRuntime, HBRuntime, __version__
from horizon_tc_ui.utils.tool_utils import (import_function_from_module,
                                            init_root_logger,
                                            on_exception_exit)

eval_postprocess = import_function_from_module('postprocess',
                                               'eval_postprocess')
calc_accuracy = import_function_from_module('postprocess', 'calc_accuracy')
gen_report = import_function_from_module('postprocess', 'gen_report')
eval_image_preprocess = import_function_from_module('preprocess',
                                                    'eval_image_preprocess')

MULTI_PROCESS_WARNING_DICT = {
    "CPUExecutionProvider": {
        "origin": "onnxruntime infering float model "
                  "does not work well with multiprocess, "
                  "the program may be blocked. "
                  "It is recommended to use single process operation",
        "quanti": ""
    },
    "CUDAExecutionProvider": {
        "origin": "GPU does not work well with multiprocess, "
                  "the program may prompt errors. "
                  "It is recommended to use single process operation",
        "quanti": "GPU does not work well with multiprocess, "
                  "the program may prompt errors. "
                  "It is recommended to use single process operation"
    }
}

SINGLE_PROCESS_WARNING_DICT = {
    "CPUExecutionProvider": {
        "origin": "",
        "quanti": "Infering with single process may take a long time."
                  " It is recommended to use multi process running"
    },
    "CUDAExecutionProvider": {
        "origin": "",
        "quanti": ""
    }
}

DEFAULT_PARALLEL_NUM = {
    "CPUExecutionProvider": {
        "origin": 1,
        "quanti": int(os.environ.get('PARALLEL_PROCESS_NUM', 10)),
    },
    "CUDAExecutionProvider": {
        "origin": 1,
        "quanti": 1,
    }
}


def nv12_split_yuv(target_size: Iterable, input_shapes: list,
                   input_data: np.ndarray) -> list:
    width, height = target_size
    image = input_data.flatten()
    y_data = image[:width * height].reshape(input_shapes[0])
    uv_data = image[width * height:].reshape(input_shapes[1])
    return [y_data, uv_data]


class ParallelExector(object):
    def __init__(self, input_layout, parallel_num):
        self._results = []
        self.input_layout = input_layout

        self.parallel_num = parallel_num
        self.validate()

        if self.parallel_num != 1:
            logging.info(f"Init {self.parallel_num} processes")
            self._pool = multiprocessing.Pool(self.parallel_num)
            self._queue = multiprocessing.Manager().Queue(self.parallel_num)

    def get_accuracy(self, annotation_path):
        return calc_accuracy(annotation_path, self._results)

    def infer(self, val_data, batch_id, total_batch):
        if self.parallel_num != 1:
            self.feed(val_data, batch_id, total_batch)
        else:
            logging.info(f"Feed batch {batch_id + 1}/{total_batch}")
            eval_result = run(val_data, self.input_layout)
            self._results.append(eval_result)

    def feed(self, val_data, batch_id, total_batch):
        self._pool.apply(func=product,
                         args=(self._queue, val_data, batch_id, total_batch))
        r = self._pool.apply_async(func=consumer,
                                   args=(self._queue, self.input_layout),
                                   error_callback=logging.error)
        self._results.append(r)

    def close(self):
        if hasattr(self, "_pool"):
            self._pool.close()
            self._pool.join()

    def validate(self):
        provider = sess.sess.get_provider()
        if sess.sess.get_input_type() == 3:
            model_type = "quanti"
        else:
            model_type = "origin"

        if self.parallel_num == 0:
            self.parallel_num = DEFAULT_PARALLEL_NUM[provider][model_type]

        if self.parallel_num == 1:
            warning_message = SINGLE_PROCESS_WARNING_DICT[provider][model_type]
        else:
            warning_message = MULTI_PROCESS_WARNING_DICT[provider][model_type]

        if warning_message:
            logging.warning(warning_message)


def product(queue, val_data, batch_id, total_batch):
    logging.info("Feed batch {}/{}".format(batch_id + 1, total_batch))
    queue.put(val_data)


def consumer(queue, input_layout):
    return run(queue.get(), input_layout)


def run(val_data, input_layout):
    input_names = sess.input_names
    output_names = sess.output_names
    model_hw_shape = sess.sess.get_hw(layout=input_layout)
    image_data, entry_dict = val_data
    # make sure pre-process logic is the same with runtime
    if isinstance(sess.sess, HB_ONNXRuntime):
        feed_data = {input_names[0]: image_data}
    else:
        image_data_processed = nv12_split_yuv(
            target_size=sess.sess.get_hw(),
            input_shapes=sess.sess.input_shapes,
            input_data=image_data)
        feed_data = dict(zip(input_names, image_data_processed))

    output = sess.run(output_names, feed_data)

    eval_result = eval_postprocess(list(output), model_hw_shape, entry_dict)
    return eval_result


def evaluate(image_path, annotation_path, val_txt_path, input_layout,
             total_image_number, parallel_num):
    model_hw_shape = sess.sess.get_hw(layout=input_layout)
    if not input_layout:
        logging.warning(f"input_layout not provided. Using {sess.layout[0]}")
        input_layout = sess.sess.layout[0]
    if val_txt_path:

        data_loader, total_image_number = eval_image_preprocess(
            image_path, annotation_path, val_txt_path, model_hw_shape,
            input_layout, sess.model_type)
    else:
        data_loader = eval_image_preprocess(image_path, annotation_path,
                                            model_hw_shape, input_layout,
                                            sess.model_type)

    val_exe = ParallelExector(input_layout, parallel_num)

    for batch_id, val_data in enumerate(data_loader):
        if batch_id >= total_image_number:
            break
        val_exe.infer(val_data, batch_id, total_image_number)
    val_exe.close()
    metric_result = val_exe.get_accuracy(annotation_path)
    gen_report(metric_result)


@click.version_option(version=__version__)
@click.command()
@click.option('-m', '--model', type=str, help='Input onnx model(.onnx) file')
@click.option('-i',
              '--image_path',
              type=str,
              help='Evaluation image directory.')
@click.option('-l',
              '--annotation_path',
              type=str,
              help='Evaluate image label path')
@click.option('-v',
              '--val_txt_path',
              type=str,
              default=None,
              help='Val txt file path')
@click.option('-y',
              '--input_layout',
              type=str,
              default="",
              help='Model input layout')
@click.option('-o',
              '--input_offset',
              type=object,
              default=None,
              help='input inference offset.')
@click.option(
    '-p',
    '--parallel_num',
    type=int,
    default=0,
    help='Parallel eval process number. '
    'The default value of evaluating fixed-point model using CPU is 10, '
    'and other defaults are 1')
@click.option('-t',
              '--total_image_number',
              type=int,
              default=50,
              help='Total Image Number')
@on_exception_exit
def main(model, image_path, annotation_path, val_txt_path, input_layout,
         input_offset, parallel_num, total_image_number):
    init_root_logger("evaluation",
                     console_level=logging.INFO,
                     file_level=logging.DEBUG)
    if input_offset:
        logging.warning("option input_offset is deprecated.")

    global sess
    sess = HBRuntime(model=model)
    evaluate(image_path, annotation_path, val_txt_path, input_layout,
             total_image_number, parallel_num)


if __name__ == '__main__':
    main()
