#include <gst/gst.h>
#include <gmodule.h>
#include "dsrectmeta.h"

// Register the element factory when the plugin is loaded
static gboolean plugin_init(GstPlugin* plugin) {
  return gst_element_register(plugin, "dsrectmeta", GST_RANK_NONE, GST_TYPE_DSRECTMETA);
}

// Export the plugin descriptor (must be C-linkage to avoid mangling)
extern "C" {
GST_PLUGIN_DEFINE(
  GST_VERSION_MAJOR,
  GST_VERSION_MINOR,
  dsrectmeta,                           // plugin name
  "Draws a rectangle via NvDsDisplayMeta", // description
  plugin_init,                          // init function
  "1.0",                                // version
  "LGPL",                               // license
  "dsrectmeta",                         // package
  "https://example.com"                 // origin (must look like a URL)
)
}
