# Copyright (c) 2020 Horizon Robotics.All Rights Reserved.
#
# The material in this file is confidential and contains trade secrets
# of Horizon Robotics Inc. This is proprietary information owned by
# Horizon Robotics Inc. No part of this work may be disclosed,
# reproduced, copied, transmitted, or used in any way for any purpose,
# without the express written permission of Horizon Robotics Inc.

import logging
import os
from typing import Iterable

import click
import matplotlib
import numpy as np

from horizon_tc_ui import HB_ONNXRuntime, HBRuntime, __version__
from horizon_tc_ui.utils.tool_utils import (import_function_from_module,
                                            init_root_logger,
                                            on_exception_exit)

postprocess = import_function_from_module('postprocess', 'postprocess')
infer_image_preprocess = import_function_from_module('preprocess',
                                                     'infer_image_preprocess')

if os.environ.get('DISPLAY', '') == '':
    print('no display found. Using non-interactive Agg backend')
    matplotlib.use('Agg')


def nv12_split_yuv(target_size: Iterable, input_shapes: list,
                   input_data: np.ndarray) -> list:
    width, height = target_size
    image = input_data.flatten()
    y_data = image[:width * height].reshape(input_shapes[0])
    uv_data = image[width * height:].reshape(input_shapes[1])
    return [y_data, uv_data]


def inference(sess: HBRuntime, image_name: str, input_layout: str) -> None:
    if input_layout is None:
        logging.warning(f"input_layout not provided. Using {sess.layout[0]}")
        input_layout = sess.layout[0]
    model_hw_shape = sess.sess.get_hw(layout=input_layout)
    input_names = sess.input_names
    output_names = sess.output_names

    origin_image, image_data = infer_image_preprocess(image_name, input_layout,
                                                      model_hw_shape,
                                                      sess.model_type)
    if isinstance(sess.sess, HB_ONNXRuntime):
        feed_data = {input_names[0]: image_data}
    else:
        image_data_processed = nv12_split_yuv(target_size=sess.sess.get_hw(),
                                              input_shapes=sess.input_shapes,
                                              input_data=image_data)
        feed_data = dict(zip(input_names, image_data_processed))
    output = sess.run(output_names, feed_data)

    postprocess(list(output), model_hw_shape, origin_image)


@click.version_option(version=__version__)
@click.command()
@click.option('-m', '--model', type=str, help='Input onnx model(.onnx) file')
@click.option('-i', '--image', type=str, help='Input image file.')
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
@on_exception_exit
def main(model, image, input_layout, input_offset):
    init_root_logger("inference",
                     console_level=logging.INFO,
                     file_level=logging.DEBUG)

    sess = HBRuntime(model=model)

    if input_offset:
        logging.warning("option input_offset is deprecated.")

    inference(sess, image, input_layout)


if __name__ == '__main__':
    main()
