#pragma once
// 演示热点为公开默认值，可在编译前更换。家庭网络配置仅保存在板上。
namespace lagoon_ap {
static constexpr char name[] = "cyber-fish";
static constexpr char password[] = "12345678";
static_assert(sizeof(password)>=9 && sizeof(password)<=64,"WPA2 passphrase length");
} // namespace lagoon_ap
