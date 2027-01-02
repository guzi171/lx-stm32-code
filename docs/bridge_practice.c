/*
 * T10-01 桥接模式迷你手写体验骨架（仅供理解架构，不参与主工程编译）
 * 目标：亲手写 3 处关键胶水代码，体会“依赖倒置 + 函数指针注入”
 */
#include <stdint.h>
#include <stddef.h>

typedef struct {
    int (*pf_on)(void);
    int (*pf_off)(void);
} mini_led_ops_t;

typedef struct {
    uint8_t         inited;
    mini_led_ops_t *ops;
} mini_led_drv_t;

/* 练习 1：完成 Driver 构造函数（空指针检查 + 防重复初始化 + 挂载 ops） */
int mini_led_inst(mini_led_drv_t *self, mini_led_ops_t *ops)
{
    /* TODO 1: 检查 self / ops / ops->pf_on / ops->pf_off 非空 */
    /* TODO 2: 若 self->inited == 1 返回 -2 防止重复构造 */
    /* TODO 3: self->ops = ops; self->inited = 1; 调用 ops->pf_off(); 返回 0 */
    (void)self;
    (void)ops;
    return -1;
}
