#pragma once
// 由 bundles.h 在 packages 内引入。内置点缀可以恢复，自定义点缀删除后释放两个扇区。
static bool hasDecoration(unsigned id){
    if(id<decorFirst)return !db||!db->ready||!(u32(db->disk.removed)&(1u<<id));
    return db&&db->ready&&id<decorFirst+decorCount&&db->disk.picture[id-decorFirst].name[0];
}
static bool manageDecoration(unsigned op,unsigned id,uint32_t seq){
    if(!db||!db->modifyPicture(op,id,seq))return false;
    if(op!=5)unlinkDecoration(id);
    return true;
}
