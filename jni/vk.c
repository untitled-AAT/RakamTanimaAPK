/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 A. Akif T.
 * İsteğe bağlı Vulkan 1.0 hesap yolu. libvulkan çalışma anında aranır; yoksa uygulama CPU ile çalışır.
 * Bütün hesap tamsayıdır, sonuçlar CPU ile birebir aynıdır. */
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include "core.h"
#include "spv_ag.h"
#include "spv_svm.h"

#define ISLEVLER(F) \
    F(vkDestroyInstance) F(vkEnumeratePhysicalDevices) F(vkGetPhysicalDeviceProperties) \
    F(vkGetPhysicalDeviceQueueFamilyProperties) F(vkGetPhysicalDeviceMemoryProperties) F(vkCreateDevice) \
    F(vkGetDeviceQueue) F(vkCreateBuffer) F(vkDestroyBuffer) F(vkGetBufferMemoryRequirements) F(vkAllocateMemory) \
    F(vkFreeMemory) F(vkBindBufferMemory) F(vkMapMemory) F(vkCreateShaderModule) F(vkCreateDescriptorSetLayout) \
    F(vkCreatePipelineLayout) F(vkCreateComputePipelines) F(vkCreateDescriptorPool) F(vkDestroyDescriptorPool) \
    F(vkAllocateDescriptorSets) F(vkUpdateDescriptorSets) F(vkCreateCommandPool) F(vkDestroyCommandPool) \
    F(vkAllocateCommandBuffers) F(vkBeginCommandBuffer) F(vkEndCommandBuffer) F(vkCmdBindPipeline) \
    F(vkCmdBindDescriptorSets) F(vkCmdPushConstants) F(vkCmdDispatch) F(vkCmdPipelineBarrier) F(vkQueueSubmit) \
    F(vkCreateFence) F(vkDestroyFence) F(vkResetFences) F(vkWaitForFences)
#define BILDIR(n) static PFN_##n n;
ISLEVLER(BILDIR)

static struct {
    VkInstance ins; VkPhysicalDevice pd; VkDevice dev; VkQueue q; uint32_t aile;
    VkPhysicalDeviceMemoryProperties mem;
    VkDescriptorSetLayout dsl; VkPipelineLayout pl; VkPipeline ag, svm;
    char ad[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE];
    int durum; /* 0 denenmedi, 1 hazır, -1 yok */
} V;
static pthread_mutex_t kilit = PTHREAD_MUTEX_INITIALIZER;

typedef struct { VkBuffer b; VkDeviceMemory m; int32_t *p; } Tampon;
typedef struct {
    Tampon t[3 * MAX_KATMAN + 4];
    int nt, bozuk;
    Tampon *giris, *cikis;
    VkDescriptorPool dp; VkCommandPool cp; VkCommandBuffer cb; VkFence fence;
} VkM;

#define DENE(x) do { if ((x) != VK_SUCCESS) goto hata; } while (0)

static int boru(const uint32_t *kod, size_t n, VkPipeline *p) {
    VkShaderModuleCreateInfo si = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, 0, 0, n, kod};
    VkShaderModule s;
    if (vkCreateShaderModule(V.dev, &si, 0, &s) != VK_SUCCESS) return -1;
    VkComputePipelineCreateInfo ci = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    ci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    ci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    ci.stage.module = s;
    ci.stage.pName = "main";
    ci.layout = V.pl;
    return vkCreateComputePipelines(V.dev, VK_NULL_HANDLE, 1, &ci, 0, p) == VK_SUCCESS ? 0 : -1;
}

static void kur(void) {
    V.durum = -1;
    void *lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return;
    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, "vkGetInstanceProcAddr");
    if (!gipa) return;
    PFN_vkCreateInstance olustur = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
    VkApplicationInfo ai = {VK_STRUCTURE_TYPE_APPLICATION_INFO, 0, "RakamSunucu", 1, 0, 0, VK_API_VERSION_1_0};
    VkInstanceCreateInfo ii = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, 0, 0, &ai};
    if (!olustur || olustur(&ii, 0, &V.ins) != VK_SUCCESS) return;
#define COZ(n) if (!(n = (PFN_##n)gipa(V.ins, #n))) return;
    ISLEVLER(COZ)
    VkPhysicalDevice pd[8];
    uint32_t npd = 8;
    if (vkEnumeratePhysicalDevices(V.ins, &npd, pd) < 0 || !npd) return;
    for (uint32_t i = 0; i < npd && !V.pd; i++) {
        VkQueueFamilyProperties qf[16];
        uint32_t nq = 16;
        vkGetPhysicalDeviceQueueFamilyProperties(pd[i], &nq, qf);
        for (uint32_t j = 0; j < nq; j++)
            if (qf[j].queueFlags & VK_QUEUE_COMPUTE_BIT) { V.pd = pd[i]; V.aile = j; break; }
    }
    if (!V.pd) return;
    VkPhysicalDeviceProperties pr;
    vkGetPhysicalDeviceProperties(V.pd, &pr);
    snprintf(V.ad, sizeof V.ad, "%s", pr.deviceName);
    vkGetPhysicalDeviceMemoryProperties(V.pd, &V.mem);
    float oncelik = 1;
    VkDeviceQueueCreateInfo qi = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, 0, 0, V.aile, 1, &oncelik};
    VkDeviceCreateInfo di = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, 0, 0, 1, &qi};
    if (vkCreateDevice(V.pd, &di, 0, &V.dev) != VK_SUCCESS) return;
    vkGetDeviceQueue(V.dev, V.aile, 0, &V.q);
    VkDescriptorSetLayoutBinding b[4];
    for (int i = 0; i < 4; i++)
        b[i] = (VkDescriptorSetLayoutBinding){i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, 0};
    VkDescriptorSetLayoutCreateInfo li = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, 0, 0, 4, b};
    DENE(vkCreateDescriptorSetLayout(V.dev, &li, 0, &V.dsl));
    VkPushConstantRange pc = {VK_SHADER_STAGE_COMPUTE_BIT, 0, 24};
    VkPipelineLayoutCreateInfo pli = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, 0, 0, 1, &V.dsl, 1, &pc};
    DENE(vkCreatePipelineLayout(V.dev, &pli, 0, &V.pl));
    if (boru(spv_ag, sizeof spv_ag, &V.ag) || boru(spv_svm, sizeof spv_svm, &V.svm)) return;
    V.durum = 1;
hata:
    return;
}

int vk_hazir(void) {
    pthread_mutex_lock(&kilit);
    if (!V.durum) kur();
    int r = V.durum == 1;
    pthread_mutex_unlock(&kilit);
    return r;
}

const char *vk_aygit(void) { return vk_hazir() ? V.ad : ""; }

static Tampon *tampon(VkM *g, size_t eleman) {
    Tampon *t = &g->t[g->nt];
    VkBufferCreateInfo bi = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, 0, 0, eleman * 4,
                             VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_SHARING_MODE_EXCLUSIVE};
    if (vkCreateBuffer(V.dev, &bi, 0, &t->b) != VK_SUCCESS) return NULL;
    g->nt++;
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(V.dev, t->b, &mr);
    uint32_t tip = 0, iste = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    while (tip < V.mem.memoryTypeCount &&
           (!(mr.memoryTypeBits & (1u << tip)) || (V.mem.memoryTypes[tip].propertyFlags & iste) != iste)) tip++;
    if (tip == V.mem.memoryTypeCount) return NULL;
    VkMemoryAllocateInfo ma = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, mr.size, tip};
    if (vkAllocateMemory(V.dev, &ma, 0, &t->m) != VK_SUCCESS) return NULL;
    if (vkBindBufferMemory(V.dev, t->b, t->m, 0) != VK_SUCCESS) return NULL;
    void *p;
    if (vkMapMemory(V.dev, t->m, 0, VK_WHOLE_SIZE, 0, &p) != VK_SUCCESS) return NULL;
    t->p = p;
    return t;
}

static int kaydet(VkM *g, VkPipeline p, Tampon *b[4], const int32_t pc[6], uint32_t n) {
    VkDescriptorSetAllocateInfo ai = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, g->dp, 1, &V.dsl};
    VkDescriptorSet ds;
    if (vkAllocateDescriptorSets(V.dev, &ai, &ds) != VK_SUCCESS) return -1;
    VkDescriptorBufferInfo bi[4];
    VkWriteDescriptorSet w[4];
    for (int i = 0; i < 4; i++) {
        bi[i] = (VkDescriptorBufferInfo){b[i]->b, 0, VK_WHOLE_SIZE};
        w[i] = (VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, ds, i, 0, 1,
                                      VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 0, &bi[i], 0};
    }
    vkUpdateDescriptorSets(V.dev, 4, w, 0, 0);
    vkCmdBindPipeline(g->cb, VK_PIPELINE_BIND_POINT_COMPUTE, p);
    vkCmdBindDescriptorSets(g->cb, VK_PIPELINE_BIND_POINT_COMPUTE, V.pl, 0, 1, &ds, 0, 0);
    vkCmdPushConstants(g->cb, V.pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, 24, pc);
    vkCmdDispatch(g->cb, (n + 63) / 64, 1, 1);
    VkMemoryBarrier mb = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, 0, VK_ACCESS_SHADER_WRITE_BIT,
                          VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(g->cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, 0, 0, 0);
    return 0;
}

static VkM *model_kur(Model *m) {
    VkM *g = calloc(1, sizeof *g);
    if (!g) return NULL;
    VkDescriptorPoolSize ps = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 4 * MAX_KATMAN};
    VkDescriptorPoolCreateInfo dpi = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, 0, 0, MAX_KATMAN, 1, &ps};
    VkCommandPoolCreateInfo cpi = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, 0, 0, V.aile};
    VkFenceCreateInfo fi = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    m->vk = g;
    g->bozuk = 1;
    DENE(vkCreateDescriptorPool(V.dev, &dpi, 0, &g->dp));
    DENE(vkCreateCommandPool(V.dev, &cpi, 0, &g->cp));
    DENE(vkCreateFence(V.dev, &fi, 0, &g->fence));
    VkCommandBufferAllocateInfo ci = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, g->cp,
                                      VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    DENE(vkAllocateCommandBuffers(V.dev, &ci, &g->cb));
    VkCommandBufferBeginInfo bbi = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    DENE(vkBeginCommandBuffer(g->cb, &bbi));
    if (m->tur == T_SVM || m->tur == T_CEKIRDEK) {
        const Svm *v = &m->svm;
        size_t n = (size_t)v->k * v->nsv;
        Tampon *z = tampon(g, v->k), *d = tampon(g, v->nsv), *s = tampon(g, (n + 3) / 4), *bos = tampon(g, 1);
        if (!z || !d || !s || !bos) goto hata;
        memset(s->p, 0, (n + 3) / 4 * 4);
        memcpy(s->p, v->sv, n); /* Android ve x86 küçük-uçludur */
        Tampon *b[4] = {z, d, s, bos};
        int32_t pc[6] = {v->k, v->nsv, m->tur == T_CEKIRDEK};
        if (kaydet(g, V.svm, b, pc, v->nsv)) goto hata;
        g->giris = z;
        g->cikis = d;
    } else {
        Tampon *x = tampon(g, 784);
        if (!x) goto hata;
        g->giris = x;
        for (int i = 0; i < m->ag.n; i++) {
            const RakamKatman *k = &m->kat[i];
            int son = i + 1 == m->ag.n, evr = k->tur == RK_EVRISIM;
            uint32_t ncik = evr ? (uint32_t)(k->H / 2) * (k->H / 2) * k->cik : k->cik;
            size_t nw = (size_t)k->gir * k->cik * (evr ? 9 : 1);
            Tampon *y = tampon(g, ncik), *w = tampon(g, nw), *p = tampon(g, 5u * k->cik);
            if (!y || !w || !p) goto hata;
            for (size_t j = 0; j < nw; j++) w->p[j] = k->w[j];
            for (int c = 0; c < k->cik; c++) {
                p->p[c] = k->b[c];
                p->p[k->cik + c] = son ? 0 : k->tavan[c];
                p->p[2 * k->cik + c] = son ? 0 : k->carp[c];
                p->p[3 * k->cik + c] = son ? 0 : k->k1[c];
                p->p[4 * k->cik + c] = son ? 0 : k->k2[c];
            }
            Tampon *b[4] = {x, y, w, p};
            int32_t pc[6] = {k->tur, k->H, k->gir, k->cik, son, (int32_t)ncik};
            if (kaydet(g, V.ag, b, pc, ncik)) goto hata;
            x = y;
        }
        g->cikis = x;
    }
    DENE(vkEndCommandBuffer(g->cb));
    g->bozuk = 0;
    return g;
hata:
    return g; /* bozuk=1: bu model Vulkan ile çalıştırılmaz */
}

int vk_uygun(const Model *m) { return m->tur == T_AG || m->tur == T_SVM || m->tur == T_CEKIRDEK; }

int vk_calistir(Model *m, const uint8_t *g28, Sonuc *s) {
    if (!vk_uygun(m) || !vk_hazir()) return -1;
    int r = -1;
    pthread_mutex_lock(&kilit);
    VkM *g = m->vk ? m->vk : model_kur(m);
    if (!g || g->bozuk) goto son;
    if (m->tur != T_AG) {
        int8_t z[MAX_K];
        svm_izdusum(&m->svm, g28, z);
        for (int i = 0; i < m->svm.k; i++) g->giris->p[i] = z[i];
    } else
        for (int i = 0; i < 784; i++) g->giris->p[i] = g28[i];
    VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 0, 0, 0, 1, &g->cb};
    if (vkResetFences(V.dev, 1, &g->fence) != VK_SUCCESS || vkQueueSubmit(V.q, 1, &si, g->fence) != VK_SUCCESS ||
        vkWaitForFences(V.dev, 1, &g->fence, VK_TRUE, 5000000000ull) != VK_SUCCESS) {
        g->bozuk = 1;
        V.durum = -1; /* aygıt kayboldu ya da takıldı: Vulkan kapatılır */
        goto son;
    }
    if (m->tur != T_AG) svm_karar(&m->svm, g->cikis->p, s);
    else ag_bitir(m, g->cikis->p, s);
    r = 0;
son:
    pthread_mutex_unlock(&kilit);
    return r;
}

void vk_model_birak(Model *m) {
    VkM *g = m->vk;
    if (!g) return;
    pthread_mutex_lock(&kilit);
    if (V.durum == 1) { /* aygıt takılıysa nesnelere dokunulmaz */
        for (int i = 0; i < g->nt; i++) {
            vkDestroyBuffer(V.dev, g->t[i].b, 0);
            if (g->t[i].m) vkFreeMemory(V.dev, g->t[i].m, 0);
        }
        if (g->fence) vkDestroyFence(V.dev, g->fence, 0);
        if (g->cp) vkDestroyCommandPool(V.dev, g->cp, 0);
        if (g->dp) vkDestroyDescriptorPool(V.dev, g->dp, 0);
    }
    pthread_mutex_unlock(&kilit);
    free(g);
    m->vk = NULL;
}
