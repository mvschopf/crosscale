#pragma once
template <typename... Args>
void ignoreLog(Args&&...) {}
#define LOG_ERR(...) ignoreLog(__VA_ARGS__)
#define LOG_INF(...) ignoreLog(__VA_ARGS__)
