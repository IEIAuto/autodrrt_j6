# YOLOv5x

## Prepare model and data

1. ONNX model

   1.1. The corresponding pt file can be obtained from URL: https://github.com/ultralytics/yolov5/releases/tag/v2.0  
   
   1.2. md5sum:   
        
        2e296b5e31bf1e1b6b8ea4bf36153ea5  yolov5l.pt  
        16150e35f707a2f07e7528b89c032308  yolov5m.pt  
        42c681cf466c549ff5ecfe86bcc491a0  yolov5s.pt  
        069a6baa2a741dec8a2d44a9083b6d6e  yolov5x.pt  
   
   1.3. After downloading the pt file, convert it into ONNX file by using the script `https://github.com/ultralytics/yolov5/blob/v2.0/models/export.py`   
   
   1.4. For the YOLOv5 model, we modified the model structure mainly at a few output nodes.We removed the 4 to 5 dimensional reshape at the end of each output branch in prototxt and moved them to be executed in post-processing. Also we added a transpose operator so that the node will be output as NHWC. This is because in Horizon's ASIC, the BPU hardware itself runs with the NHWC layout, so the modification allows the BPU to dump the results directly without introducing additional transpose in the quantized model
   
   1.5. md5sum of the ONNX model in Horizon's model_zoo: 10a5917657cbfc6e07db1fff81f980fd  YOLOv5x.onnx

2. COCO validation dataset is used for evaluating model accuracy. It can be downloaded from COCO official website: http://cocodataset.org/

3. Calibration dataset: extract 50 images from your COCO validation dataset to serve as calibration dataset

4. Original floating-point model accuracy: `[IoU=0.50:0.95] = 0.481`

5. Note: to ensure the optimal performance on the board side, the Dequantize node of the bin model was removed after compiling the bin model
