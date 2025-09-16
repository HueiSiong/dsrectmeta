#include "dsrectmeta.h"
#include <gst/gst.h>
#include <gst/video/video.h>
#include <dlfcn.h>

extern "C" {
#include "nvdsmeta.h"
#include "nvbufsurface.h"
}

/* Pads */
static GstStaticPadTemplate sink_tmpl = GST_STATIC_PAD_TEMPLATE(
  "sink", GST_PAD_SINK, GST_PAD_ALWAYS,
  GST_STATIC_CAPS("video/x-raw(memory:NVMM)")
);
static GstStaticPadTemplate src_tmpl = GST_STATIC_PAD_TEMPLATE(
  "src", GST_PAD_SRC, GST_PAD_ALWAYS,
  GST_STATIC_CAPS("video/x-raw(memory:NVMM)")
);

/* Instance */
struct _GstDsRectMeta {
  GstBaseTransform parent;
  gint   x, y, width, height, thickness;
  guint  r, g, b, a;
  gint   half;
  gdouble half_scale;
};

G_DEFINE_TYPE(GstDsRectMeta, gst_dsrectmeta, GST_TYPE_BASE_TRANSFORM)

/* Properties */
enum {
  PROP_0,
  PROP_X, PROP_Y, PROP_W, PROP_H, PROP_THICKNESS,
  PROP_R, PROP_G, PROP_B, PROP_A,
  PROP_HALF, PROP_HALF_SCALE
};

static void gst_dsrectmeta_set_property(GObject* obj, guint id, const GValue* v, GParamSpec* ps) {
  auto* s = GST_DSRECTMETA(obj);
  switch (id) {
    case PROP_X: s->x = g_value_get_int(v); break;
    case PROP_Y: s->y = g_value_get_int(v); break;
    case PROP_W: s->width = g_value_get_int(v); break;
    case PROP_H: s->height = g_value_get_int(v); break;
    case PROP_THICKNESS: s->thickness = g_value_get_int(v); break;
    case PROP_R: s->r = g_value_get_uint(v); break;
    case PROP_G: s->g = g_value_get_uint(v); break;
    case PROP_B: s->b = g_value_get_uint(v); break;
    case PROP_A: s->a = g_value_get_uint(v); break;
    case PROP_HALF: s->half = g_value_get_int(v); break;
    case PROP_HALF_SCALE: s->half_scale = g_value_get_double(v); break;
    default: G_OBJECT_WARN_INVALID_PROPERTY_ID(obj,id,ps);
  }
}
static void gst_dsrectmeta_get_property(GObject* obj, guint id, GValue* v, GParamSpec* ps) {
  auto* s = GST_DSRECTMETA(obj);
  switch (id) {
    case PROP_X: g_value_set_int(v, s->x); break;
    case PROP_Y: g_value_set_int(v, s->y); break;
    case PROP_W: g_value_set_int(v, s->width); break;
    case PROP_H: g_value_set_int(v, s->height); break;
    case PROP_THICKNESS: g_value_set_int(v, s->thickness); break;
    case PROP_R: g_value_set_uint(v, s->r); break;
    case PROP_G: g_value_set_uint(v, s->g); break;
    case PROP_B: g_value_set_uint(v, s->b); break;
    case PROP_A: g_value_set_uint(v, s->a); break;
    case PROP_HALF: g_value_set_int(v, s->half); break;
    case PROP_HALF_SCALE: g_value_set_double(v, s->half_scale); break;
    default: G_OBJECT_WARN_INVALID_PROPERTY_ID(obj,id,ps);
  }
}

/* Resolve DS batch-meta helpers at runtime (portable across DS variants) */
static NvDsBatchMeta* ds_get_batch_meta(GstBuffer* buf) {
  static bool inited=false;
  static void* h=nullptr;
  typedef NvDsBatchMeta* (*GetMetaFn)(GstBuffer*);
  typedef GType (*ApiTypeFn)(void);
  static GetMetaFn p_gst = nullptr;
  static GetMetaFn p_nvds = nullptr;
  static ApiTypeFn p_api = nullptr;

  if (!inited) {
    h = dlopen("libnvds_meta.so", RTLD_LAZY | RTLD_GLOBAL);
    if (h) {
      p_gst = (GetMetaFn) dlsym(h, "gst_buffer_get_nvds_batch_meta");
      p_nvds = (GetMetaFn) dlsym(h, "nvds_batch_meta_from_gst_buffer");
      p_api  = (ApiTypeFn) dlsym(h, "nvds_batch_meta_api_get_type");
    }
    inited = true;
  }
  if (p_gst)  return p_gst(buf);
  if (p_nvds) return p_nvds(buf);
  if (p_api) {
    GstMeta* m = gst_buffer_get_meta(buf, p_api());
    return (NvDsBatchMeta*) m;
  }
  return nullptr;
}

static GstFlowReturn gst_dsrectmeta_transform_ip(GstBaseTransform* base, GstBuffer* buf)
{
  auto* self = GST_DSRECTMETA(base);
  NvDsBatchMeta* batch_meta = ds_get_batch_meta(buf);
  if (!batch_meta) return GST_FLOW_OK;

  for (NvDsMetaList* l = batch_meta->frame_meta_list; l; l = l->next) {
    auto* fmeta = (NvDsFrameMeta*) l->data;

    int rx = self->x, ry = self->y, rw = self->width, rh = self->height;

    if (self->half != 0 && self->half_scale > 0.0) {
      int half_w  = rw / 2;
      int left_w  = half_w, right_w = rw - half_w;
      if (self->half == 1) left_w  = int(left_w  * self->half_scale);
      if (self->half == 2) right_w = int(right_w * self->half_scale);
      if (self->half == 1) {
        rw = left_w + right_w;              // left edge fixed
      } else {
        int old_right = rx + rw;            // right edge fixed
        rw = left_w + right_w;
        rx = old_right - rw;
      }
    }

    NvDsDisplayMeta* dmeta = nvds_acquire_display_meta_from_pool(batch_meta);
    dmeta->num_rects = 1;
    NvOSD_RectParams& rp = dmeta->rect_params[0];
    rp.left   = rx;
    rp.top    = ry;
    rp.width  = rw;
    rp.height = rh;
    rp.border_width = self->thickness;
    rp.has_bg_color = 0;
    rp.border_color = NvOSD_ColorParams{
      self->r/255.f, self->g/255.f, self->b/255.f, self->a/255.f
    };
    nvds_add_display_meta_to_frame(fmeta, dmeta);
  }
  return GST_FLOW_OK;
}

static gboolean passthrough_caps(GstBaseTransform*, GstCaps*, GstCaps*) { return TRUE; }

static void gst_dsrectmeta_class_init(GstDsRectMetaClass* klass)
{
  auto* gobj = G_OBJECT_CLASS(klass);
  gobj->set_property = gst_dsrectmeta_set_property;
  gobj->get_property = gst_dsrectmeta_get_property;

  auto* eclass = GST_ELEMENT_CLASS(klass);
  gst_element_class_set_static_metadata(
    eclass,
    "dsrectmeta",
    "Filter/Effect/Video",
    "Attach NvDsDisplayMeta rectangle to frames",
    "You <you@example.com>"
  );
  gst_element_class_add_pad_template(eclass, gst_static_pad_template_get(&sink_tmpl));
  gst_element_class_add_pad_template(eclass, gst_static_pad_template_get(&src_tmpl));

  auto* bclass = GST_BASE_TRANSFORM_CLASS(klass);
  bclass->transform_ip = gst_dsrectmeta_transform_ip;
  bclass->set_caps     = passthrough_caps;

  /* Install properties (READWRITE) */
  g_object_class_install_property(gobj, PROP_X, g_param_spec_int("x","x","X",0,8192,120,G_PARAM_READWRITE));
  g_object_class_install_property(gobj, PROP_Y, g_param_spec_int("y","y","Y",0,8192,100,G_PARAM_READWRITE));
  g_object_class_install_property(gobj, PROP_W, g_param_spec_int("width","width","Width",0,8192,400,G_PARAM_READWRITE));
  g_object_class_install_property(gobj, PROP_H, g_param_spec_int("height","height","Height",0,8192,250,G_PARAM_READWRITE));
  g_object_class_install_property(gobj, PROP_THICKNESS, g_param_spec_int("thickness","thickness","Border px",1,200,6,G_PARAM_READWRITE));
  g_object_class_install_property(gobj, PROP_R, g_param_spec_uint("r","r","Red 0..255",0,255,255,G_PARAM_READWRITE));
  g_object_class_install_property(gobj, PROP_G, g_param_spec_uint("g","g","Green 0..255",0,255,0,G_PARAM_READWRITE));
  g_object_class_install_property(gobj, PROP_B, g_param_spec_uint("b","b","Blue 0..255",0,255,0,G_PARAM_READWRITE));
  g_object_class_install_property(gobj, PROP_A, g_param_spec_uint("a","a","Alpha 0..255",0,255,255,G_PARAM_READWRITE));
  g_object_class_install_property(gobj, PROP_HALF,
    g_param_spec_int("half","half","0:none 1:left 2:right",0,2,0,G_PARAM_READWRITE));
  g_object_class_install_property(gobj, PROP_HALF_SCALE,
    g_param_spec_double("half-scale","half-scale","Scale factor",0.0,10.0,1.0,G_PARAM_READWRITE));
}

static void gst_dsrectmeta_init(GstDsRectMeta* self)
{
  /* sensible defaults */
  self->x = 120; self->y = 100; self->width = 400; self->height = 250; self->thickness = 6;
  self->r = 255; self->g = 0; self->b = 0; self->a = 255;
  self->half = 0; self->half_scale = 1.0;

  gst_base_transform_set_in_place     (GST_BASE_TRANSFORM(self), TRUE);
  gst_base_transform_set_passthrough  (GST_BASE_TRANSFORM(self), TRUE);
}
