// backend.py 把本段插入共享的 NOR 测试替身。所有地址均对应内存数组。
struct Partition {
    uint32_t address,size;
    int *flash_chip=esp_flash_default_chip;
    int type=1,subtype=0x40;
    const char *label="fishnotes";
    bool encrypted=false;
};
using esp_partition_t=Partition;
constexpr int ESP_PARTITION_TYPE_DATA=1,SPI_FLASH_MMAP_DATA=1;
using spi_flash_mmap_handle_t=int;
static std::vector<Partition> partitions={
    {0x9000,0x6000},{0xf000,0x1000},{0x10000,0x1f0000},
    {0x200000,0x30000,esp_flash_default_chip,1,0x43,"boxres"},
    {0x280000,0x50000,esp_flash_default_chip,1,0x44,"boxplay"},
    {0x3c0000,0x40000}
};

static void verifyPartitions(bool (*begin)()){
    assert(begin());
    const auto original=partitions.back();
    partitions.back().encrypted=true;assert(!begin());partitions.back()=original;
    partitions.back().label="wrong";assert(!begin());partitions.back()=original;
    partitions.back().subtype=0;assert(!begin());partitions.back()=original;
    partitions.back().type=0;assert(!begin());partitions.back()=original;
    partitions.back().size-=4096;assert(!begin());partitions.back()=original;
    partitions.push_back({0x3c0000,0x1000});assert(!begin());partitions.pop_back();
    partitions.pop_back();assert(!begin());partitions.push_back(original);
    assert(begin());
}
