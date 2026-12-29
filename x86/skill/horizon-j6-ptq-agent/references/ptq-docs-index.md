# PTQ Docs Index

HTML root: `references/ptq-docs-full`
Text extracts: `references/ptq-docs-text`
Pages: 26

Use the text extracts for fast `rg` search and open the HTML snapshot only when structure or tables are needed.

```bash
rg -n "quant_config|calibration_type|hb_verifier|int16|精度|性能" "$SKILL_DIR/references/ptq-docs-text"
```

## Pages

### 数据归一化处理参数配置说明

- HTML: `ptq-docs-full/ptq_appendix/normalize_introduction.html`
- Text: `ptq-docs-text/ptq_appendix__normalize_introduction.txt`
- Characters: 1898
- Headings:
  - #数据归一化处理参数配置说明
  - #参数说明解析
  - #计算公式及示例说明

### 图片处理transformer说明

- HTML: `ptq-docs-full/ptq_appendix/transformer.html`
- Text: `ptq-docs-text/ptq_appendix__transformer.txt`
- Characters: 12243
- Headings:
  - #图片处理transformer说明
  - #AddTransformer
  - #MeanTransformer
  - #ScaleTransformer
  - #NormalizeTransformer
  - #TransposeTransformer
  - #HWC2CHWTransformer
  - #CHW2HWCTransformer
  - #CenterCropTransformer
  - #PILCenterCropTransformer
  - #LongSideCropTransformer
  - #PadResizeTransformer
  - #ResizeTransformer
  - #PILResizeTransformer
  - #ShortLongResizeTransformer
  - #PadTransformer
  - #ShortSideResizeTransformer
  - #PaddedCenterCropTransformer
  - #BGR2RGBTransformer
  - #RGB2BGRTransformer
  - #RGB2GRAYTransformer
  - #BGR2GRAYTransformer
  - #RGB2GRAY_128Transformer
  - #RGB2YUV444Transformer
  - #BGR2YUV444Transformer
  - #BGR2YUV444_128Transformer
  - #RGB2YUV444_128Transformer
  - #BGR2YUVBT601VIDEOTransformer
  - #RGB2YUVBT601VIDEOTransformer
  - #YUVTransformer

### 训练后量化（PTQ）常见问题

- HTML: `ptq-docs-full/ptq_faq_troubleshooting/ptq_faq.html`
- Text: `ptq-docs-text/ptq_faq_troubleshooting__ptq_faq.txt`
- Characters: 6643
- Keywords: hb_compile, hb_verifier, HBRuntime, calibration, quant_config, int16, 精度, 性能, 校准, 量化, 一致性, cosine, debug
- Headings:
  - #训练后量化（PTQ）常见问题
  - #模块准备&算子支持
  -   #如何准备地平线支持转换的浮点模型？
  -   #如何验证原始浮点 ONNX 模型的正确性？
  -   #如何转换 fp16 的模型？
  -   #如何修改模型的输入 layout？
  - #模型转换
  -   #如何理解yaml文件中的编译器优化等级参数？
  -   #如何编译得到多 batch 模型？
  -   #多输入模型在转换过程中，模型输入顺序发生变化，此种情况正常么？
  -   #如何理解PTQ模型转换过程中的主动量化和被动量化？
  -   #如何理解 shape_inference_fail.onnx？
  -   #如何理解 log 中模型输入输出 shape 为 0？
  -   #如何理解optimized模型中算子发生变化？
  -   #在转换流程中，hb_compile打印日志中Calibrated Cosine列出现nan的几种情况以及导致此类问题的原因？
  - #模型性能
  -   #如何理解BPU加速和CPU计算两种形式？
  -   #是否有硬件支持模型输入颜色空间转换？
  -   #如何理解编译器优化等级？
  -   #如何处理模型首尾部的量化/反量化算子？
  -   #如何使用 unitconv 算子优化模型性能？
  -   #如何理解模型分段的性能影响？
  - #模型精度
  -   #是否支持 int16/int32计算？
  -   #如何正确处理模型的校准数据？
  -   #如何 dump 模型中间层输出？
  -   #如何理解模型尾部部分BPU可加速算子运行在CPU上？

### 常见故障处理

- HTML: `ptq-docs-full/ptq_faq_troubleshooting/troubleshooting.html`
- Text: `ptq-docs-text/ptq_faq_troubleshooting__troubleshooting.txt`
- Characters: 683
- Headings:
  - #常见故障处理
  - #Segmentation fault：core dumped
  - #ERROR Wrong mean_value num received
  - #ERROR The input model is invalid

### 常见算法模型示例

- HTML: `ptq-docs-full/ptq_sample/algorithm_sample.html`
- Text: `ptq-docs-text/ptq_sample__algorithm_sample.txt`
- Characters: 14235
- Keywords: hb_compile, calibration, 精度, 性能, 校准, 量化
- Headings:
  - #常见算法模型示例
  - #位置路径
  - #如何准备数据集
  -   #数据集下载地址
  -   #数据集参考结构
  - #如何准备模型
  -   #MobileNetv1
  -   #MobileNetv2
  -   #ResNet50
  -   #GoogleNet
  -   #EfficientNet_Lite0/1/2/3/4
  -   #Vargconvnet
  -   #Efficientnasnet_m
  -   #Efficientnasnet_s
  -   #ResNet18
  -   #YOLOv2_Darknet19
  -   #YOLOv3_Darknet53
  -   #YOLOv5x
  -   #SSD_MobileNetv1
  -   #Efficientdetd0
  -   #CenterNet_Resnet101
  -   #Fcos_efficientnetb0
  -   #Yolov4
  -   #YOLOv3_VargDarknet
  -   #Fcos_resnet50
  -   #Fcos_resnext101
  -   #Unet_mobilenet
  -   #DeeplabV3plus_efficientnetb0
  -   #Fastscnn_efficientnetb0
  -   #Deeplabv3plus_dilation1248

### 发布物介绍

- HTML: `ptq-docs-full/ptq_sample/general_description.html`
- Text: `ptq-docs-text/ptq_sample__general_description.txt`
- Characters: 902
- Keywords: calibration, 精度, 校准, 量化
- Headings:
  - #发布物介绍
  - #模型量化示例包 horizon_model_convert_sample
  - #模型库model_zoo

### 精度debug工具

- HTML: `ptq-docs-full/ptq_tool/accuracy_debug.html`
- Text: `ptq-docs-text/ptq_tool__accuracy_debug.txt`
- Characters: 26227
- Keywords: calibration, 精度, 校准, 量化, 余弦, cosine, debug
- Headings:
  - #精度debug工具
  - #快速上手
  -   #校准模型与数据的保存
  -   #精度debug模块导入与使用
  -   #分析结果展示
  - #功能说明文档
  -   #get_sensitivity_of_nodes
  -   #plot_acc_error
  -   #plot_distribution
  -   #get_channelwise_data_distribution
  -   #sensitivity_analysis
  -   #runall

### 模型验证

- HTML: `ptq-docs-full/ptq_tool/hb_compile/check.html`
- Text: `ptq-docs-text/ptq_tool__hb_compile__check.txt`
- Characters: 1428
- Keywords: hb_compile, HBRuntime, quant_config, 量化
- Headings:
  - #模型验证
  - #使用方法
  - #命令行参数

### 模型量化编译

- HTML: `ptq-docs-full/ptq_tool/hb_compile/convert.html`
- Text: `ptq-docs-text/ptq_tool__hb_compile__convert.txt`
- Characters: 15365
- Keywords: hb_compile, calibration, quant_config, int16, float16, 精度, 性能, 校准, 量化, debug
- Headings:
  - #模型量化编译
  - #使用方法
  - #命令行参数
  - #配置文件具体参数信息
  -   #模型参数组
  -   #输入信息参数组
  -   #校准参数组
  -   #编译参数组
  - #param_value配置
  - #配置文件模板

### 模型修改及HBIR模型编译

- HTML: `ptq-docs-full/ptq_tool/hb_compile/modify.html`
- Text: `ptq-docs-text/ptq_tool__hb_compile__modify.txt`
- Characters: 467
- Keywords: hb_compile, 性能, 量化
- Headings:
  - #模型修改及HBIR模型编译
  - #使用方法
  - #命令行参数

### quant_config说明

- HTML: `ptq-docs-full/ptq_tool/hb_compile/quant_config.html`
- Text: `ptq-docs-text/ptq_tool__hb_compile__quant_config.txt`
- Characters: 4794
- Keywords: calibration, calibration_type, quant_config, max_percentile, int16, float16, 精度, 校准, 量化, cosine
- Headings:
  - #quant_config说明
  - #配置节点计算精度
  -   #配置全局的模型计算精度
  -   #配置某类算子的计算精度
  -   #配置某个节点的计算精度
  - #配置模型校准参数
  -   #配置激活校准参数
  -   #配置权重校准参数
  - #配置校准参数搜索方法
  -   #配置modelwise搜索方法
  -   #配置layerwise搜索方法
  - #json模板配置示例
  - #int16配置说明

### hb_compile工具

- HTML: `ptq-docs-full/ptq_tool/hb_compile.html`
- Text: `ptq-docs-text/ptq_tool__hb_compile.txt`
- Characters: 394
- Keywords: hb_compile, 校准, 量化
- Headings:
  - #hb_compile工具

### hb_config_generator工具

- HTML: `ptq-docs-full/ptq_tool/hb_config_generator.html`
- Text: `ptq-docs-text/ptq_tool__hb_config_generator.txt`
- Characters: 859
- Headings:
  - #hb_config_generator工具
  - #使用方法
  - #命令行参数
  - #输出内容说明

### hb_eval_preprocess工具

- HTML: `ptq-docs-full/ptq_tool/hb_eval_preprocess.html`
- Text: `ptq-docs-text/ptq_tool__hb_eval_preprocess.txt`
- Characters: 982
- Keywords: 精度
- Headings:
  - #hb_eval_preprocess工具
  - #使用方法
  - #命令行参数
  - #输出内容说明

### hb_model_info工具

- HTML: `ptq-docs-full/ptq_tool/hb_model_info.html`
- Text: `ptq-docs-text/ptq_tool__hb_model_info.txt`
- Characters: 2652
- Keywords: calibration, calibration_type, max_percentile, debug
- Headings:
  - #hb_model_info工具
  - #使用方法
  - #命令行参数
  - #输出内容说明

### hb_verifier工具

- HTML: `ptq-docs-full/ptq_tool/hb_verifier.html`
- Text: `ptq-docs-text/ptq_tool__hb_verifier.txt`
- Characters: 3625
- Keywords: hb_compile, hb_verifier, 校准, 量化, 一致性, 余弦
- Headings:
  - #hb_verifier工具
  - #支持范围
  - #使用方式
  - #命令行参数
  - #参考使用场景样例
  - #输出内容说明
  -   #余弦相似度对比
  -   #输出一致性对比

### HBRuntime推理库

- HTML: `ptq-docs-full/ptq_tool/hbruntime.html`
- Text: `ptq-docs-text/ptq_tool__hbruntime.txt`
- Characters: 2620
- Keywords: HBRuntime
- Headings:
  - #HBRuntime推理库
  - #使用方法及说明
  - #使用示例参考
  -   #ONNX模型推理
  -   #HBIR模型推理
  -   #HBM模型推理

### PTQ转换工具阅读概览

- HTML: `ptq-docs-full/ptq_tool/tool_overview.html`
- Text: `ptq-docs-text/ptq_tool__tool_overview.txt`
- Characters: 852
- Keywords: hb_compile, hb_verifier, HBRuntime, 精度, 校准, 量化, 一致性, 余弦, debug
- Headings:
  - #PTQ转换工具阅读概览

### 模型精度分析

- HTML: `ptq-docs-full/ptq_usage/accuracy_evaluation.html`
- Text: `ptq-docs-text/ptq_usage__accuracy_evaluation.txt`
- Characters: 1190
- Keywords: HBRuntime, 精度, 校准, 量化
- Headings:
  - #模型精度分析

### 模型精度调优

- HTML: `ptq-docs-full/ptq_usage/accuracy_tune.html`
- Text: `ptq-docs-text/ptq_usage__accuracy_tune.txt`
- Characters: 1700
- Keywords: quant_config, int16, float16, 混合精度, 精度, 校准, 量化, debug
- Headings:
  - #模型精度调优
  - #精度调优建议
  -   #量化方法
  -   #计算精度
  - #精度debug工具
  - #量化精度调优流程

### 验证模型

- HTML: `ptq-docs-full/ptq_usage/check_model.html`
- Text: `ptq-docs-text/ptq_usage__check_model.txt`
- Characters: 957
- Keywords: hb_compile
- Headings:
  - #验证模型
  - #使用hb_compile 工具验证模型
  - #验证结果

### 浮点模型准备

- HTML: `ptq-docs-full/ptq_usage/model_prepare.html`
- Text: `ptq-docs-text/ptq_usage__model_prepare.txt`
- Characters: 1117
- Keywords: HBRuntime, 精度
- Headings:
  - #浮点模型准备

### 模型性能分析

- HTML: `ptq-docs-full/ptq_usage/performance_evaluation.html`
- Text: `ptq-docs-text/ptq_usage__performance_evaluation.txt`
- Characters: 569
- Keywords: hb_compile, 性能, 量化
- Headings:
  - #模型性能分析
  - #使用hb_compile 工具
  - #调用 API 接口

### 校准数据集准备

- HTML: `ptq-docs-full/ptq_usage/prepare_calibration_data.html`
- Text: `ptq-docs-text/ptq_usage__prepare_calibration_data.txt`
- Characters: 2633
- Keywords: calibration, 精度, 校准
- Headings:
  - #校准数据集准备

### 模型量化与编译

- HTML: `ptq-docs-full/ptq_usage/quantize_compile.html`
- Text: `ptq-docs-text/ptq_usage__quantize_compile.txt`
- Characters: 6254
- Keywords: hb_compile, 精度, 性能, 校准, 量化, 一致性, 余弦, cosine
- Headings:
  - #模型量化与编译
  - #使用hb_compile工具转换模型
  - #转换内部过程解读
  - #转换结果解读
  - #转换产出物解读

### PTQ转换原理及流程

- HTML: `ptq-docs-full/ptq_workflow.html`
- Text: `ptq-docs-text/ptq_workflow.txt`
- Characters: 5274
- Keywords: hb_compile, HBRuntime, 精度, 性能, 校准, 量化, cosine
- Headings:
  - #PTQ转换原理及流程
  - #概览
  - #PTQ转换流程说明
  - #模型转换过程详解
  -   #模型检查
  -   #准备校准图片
  -   #模型转换
  -   #单张图片的模型推理
  -   #模型精度验证
  -   #[参考]支持的校准方法
  -   #[参考]OP列表
