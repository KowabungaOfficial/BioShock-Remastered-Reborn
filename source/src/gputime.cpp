// Only for tests ("gpu <ms>" of remote.cpp): how long the graphics card works on each part of a picture. Time stamps between the
// parts; what lies between two of them counts for the first one's name.
#include "common.h"
#include <map>
#include <string>
#include <algorithm>
bool g_gpuTime = false;
namespace { struct Set { ID3D11Query *whole = nullptr, *q[400] = {}; const char* name[400]; int n = 0; bool open = false, wait = false; } s_f[8]; int s_i = 0; ID3D11Device* s_d = nullptr; std::map<std::string, double> s_sum; std::map<std::string, int> s_n; int s_frames = 0; }
void GpuMark(ID3D11DeviceContext* c, const char* name) {
    if (!g_gpuTime) return; Set& f = s_f[s_i]; if (!f.open || f.n >= 400 || (f.n && f.name[f.n - 1] == name)) return;
    if (!f.q[f.n]) { D3D11_QUERY_DESC d = {D3D11_QUERY_TIMESTAMP, 0}; if (FAILED(s_d->CreateQuery(&d, &f.q[f.n]))) return; } f.name[f.n] = name; c->End(f.q[f.n++]); }
void GpuFrame(ID3D11DeviceContext* c, ID3D11Device* d) {
    if (!g_gpuTime) return; s_d = d; Set& f = s_f[s_i]; if (f.open) { GpuMark(c, "end"); c->End(f.whole); f.open = false; f.wait = true; }
    s_i = (s_i + 1) % 8; Set& o = s_f[s_i];
    if (o.wait) { D3D11_QUERY_DATA_TIMESTAMP_DISJOINT j; o.wait = false; if (c->GetData(o.whole, &j, sizeof j, 0) == S_OK && !j.Disjoint && o.n > 1) { UINT64 a = 0, b; bool ok = c->GetData(o.q[0], &a, 8, 0) == S_OK; if (ok) ++s_frames; for (int i = 1; ok && i < o.n; ++i) { if (c->GetData(o.q[i], &b, 8, 0) != S_OK) break; s_sum[o.name[i - 1]] += (double)(b - a) * 1000 / j.Frequency; ++s_n[o.name[i - 1]]; a = b; } } }
    if (!o.whole) { D3D11_QUERY_DESC q = {D3D11_QUERY_TIMESTAMP_DISJOINT, 0}; if (FAILED(d->CreateQuery(&q, &o.whole))) return; } o.n = 0; o.open = true; c->Begin(o.whole); GpuMark(c, "start"); }
void GpuReport(FILE* f, int ms) {
    s_sum.clear(); s_n.clear(); s_frames = 0; g_gpuTime = true; Sleep(ms); g_gpuTime = false; Sleep(60); std::vector<std::pair<double, std::string>> v; double all = 0; const int n = std::max(1, s_frames); for (auto& s : s_sum) { v.push_back({s.second / n, s.first}); all += s.second / n; } std::sort(v.rbegin(), v.rend());
    fprintf(f, "%d pictures, %.3f ms each:", s_frames, all); for (auto& x : v) if (x.first > .002) fprintf(f, " %s %.3f (%.1fx)", x.second.c_str(), x.first, (double)s_n[x.second] / n); fprintf(f, "\n"); for (Set& s : s_f) s.open = s.wait = false; }
