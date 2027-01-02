#pragma once
// 仅供 S3 的 voicewake_model.c 包含。沿用 ESP-SR v1.9.5 只读模型描述符。
// 两份模型只由音频任务串行使用。停止 MultiNet 时先销毁推理上下文再摘下映射。
#include <string.h>
#include "esp_mn_iface.h"
#include "esp_err.h"

extern const esp_mn_iface_t esp_sr_multinet5_quantized8;
static char mn_name[] = "mn5q8_cn";
static char mn_description[] = "MN5Q8_v2_chinese_8_0.9_0.90";
static char *mn_files[] = {(char *)"mn5q8_data", (char *)"mn5q8_index", (char *)"_MODEL_INFO_"};
static char *mn_data[3];
static model_iface_data_t *active_mn;
static int mn_sizes[] = {2201963, 1536, 160};
static srmodel_data_t mn_model = {3, mn_files, mn_data, mn_sizes};
static char *all_names[] = {name, mn_name};
static char *all_info[] = {(char *)wake_description, mn_description};
static srmodel_data_t *all_models[] = {&model, &mn_model};
static srmodel_list_t both = {
    .model_name = all_names, .model_info = all_info, .num = 2, .model_data = all_models
};

srmodel_list_t *get_static_srmodels(void) { return mn_data[0] ? &both : &bank; }

int cb_mn_bind(const uint8_t *p, size_t len) {
    if (active_mn) return 0;
    if (!p) {
        memset(mn_data, 0, sizeof(mn_data));
        return 1;
    }
    // 宿主已核对整个 ZIP 的摘要，模型格式另受当前 MultiNet 小版本约束。
    if (len != 2203659u || ((uintptr_t)p & 15u) ||
        memcmp(p+132, mn_description, sizeof(mn_description)-1) || p[159] != '\n')
        return 0;
    mn_data[2] = (char *)p;
    mn_data[1] = (char *)p + 160;
    mn_data[0] = (char *)p + 1696;
    return 1;
}

// 上游 create/destroy 通过这三个入口管理命令链。仅注册一个中文模型，
// 链节点和字符串由 mn:: 的 PSRAM 池持有。生命周期绑定到唯一的模型实例。
static esp_mn_node_t command_root;
const esp_mn_iface_t *esp_mn_handle_from_name(char *model_name) {
    return model_name && !strcmp(model_name, mn_name) ? &esp_sr_multinet5_quantized8 : NULL;
}
esp_err_t esp_mn_commands_alloc(const esp_mn_iface_t *iface, model_iface_data_t *instance) {
    if (active_mn || !instance || iface != &esp_sr_multinet5_quantized8) return ESP_ERR_INVALID_ARG;
    active_mn = instance;
    command_root.next = NULL;
    return ESP_OK;
}
esp_mn_node_t *cb_mn_root(model_iface_data_t *instance) {
    return instance && instance == active_mn ? &command_root : NULL;
}
esp_err_t esp_mn_commands_free(void) {
    command_root.next = NULL;
    active_mn = NULL;
    return ESP_OK;
}
