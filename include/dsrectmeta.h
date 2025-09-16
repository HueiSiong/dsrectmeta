#pragma once
#include <gst/gst.h>
#include <gst/base/gstbasetransform.h>

G_BEGIN_DECLS

#define GST_TYPE_DSRECTMETA (gst_dsrectmeta_get_type())
G_DECLARE_FINAL_TYPE(GstDsRectMeta, gst_dsrectmeta, GST, DSRECTMETA, GstBaseTransform)

G_END_DECLS
