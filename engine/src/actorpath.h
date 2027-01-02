#pragma once
// 局部横坐标和切线方向。面向右侧的原图随负速度翻转；正面、静止姿势沿用指定朝向。
// 只读当前时刻的轨迹，实屏、分条绘制与网页即使跳过帧也不需要共享上一帧。
struct ActorPath {
    float x,vx;
    inline bool left() const {return vx<0;}
    inline bool left(bool idle) const {
        return vx<-.001f || (vx<=.001f && idle);
    }
    inline int heading(int idle=1) const {return left(idle<0)?-1:1;}
    // 目标可能也在移动。求混合后位置的导数，不能只用目标与当前位置之差。
    inline void toward(float goal,float speed,float weight,float slope){
        vx+=(speed-vx)*weight+(goal-x)*slope;
        x+=(goal-x)*weight;
    }
    static inline float easeSlope(float u,float rate){
        return (u<=0.f||u>=1.f)?0.f:6.f*rate*u*(1.f-u);
    }
    // 配套时间窗的入场与退出不重叠。
    static inline float slope(float age,float span,float enter=1.6f,float exit=1.4f){
        return easeSlope(age*enter,enter)-easeSlope((span-age)*exit,exit);
    }
    // 惯性动物保留真实转身角度。横向速度已换向、身体尚在回转时先收住横移。
    inline float glide(float dt,bool facingLeft) const {
        return left(facingLeft)==facingLeft?x+vx*dt:x;
    }
    // 本地坐标的抬脚相位为 sin>0，故脚尖从后向前移动，着地相位才向后推。
    static inline float stride(float cosine){return -cosine;}
};
