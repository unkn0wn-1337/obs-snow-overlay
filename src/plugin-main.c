#include <obs-module.h>
#include <string.h>

OBS_DECLARE_MODULE()

extern struct obs_source_info snow_source_info;

struct text_entry {
	const char *key;
	const char *en;
	const char *de;
};

static const struct text_entry texts[] = {
	{"SnowSource", "OBS Snow Overlay", "OBS Snow Overlay"},
	{"GroupGeneral", "General", "Allgemein"},
	{"Width", "Width", "Breite"},
	{"Height", "Height", "Höhe"},
	{"Count", "Flake Count", "Anzahl Flocken"},
	{"GroupAppearance", "Appearance", "Aussehen"},
	{"MinSize", "Min Size", "Min. Größe"},
	{"MaxSize", "Max Size", "Max. Größe"},
	{"Color", "Color", "Farbe"},
	{"Opacity", "Opacity (%)", "Deckkraft (%)"},
	{"Softness", "Edge Softness", "Kantenweichheit"},
	{"GroupMotion", "Motion", "Bewegung"},
	{"Speed", "Speed", "Geschwindigkeit"},
	{"Wind", "Wind", "Wind"},
	{"Gusts", "Wind Gusts", "Windböen"},
	{"Sway", "Sway", "Pendeln"},
	{"GroupLayer", "Depth & Layer", "Tiefe & Ebene"},
	{"Depth", "Depth Effect", "Tiefeneffekt"},
	{"LayerMode", "Layer", "Ebene"},
	{"LayerAll", "All flakes", "Alle Flocken"},
	{"LayerBackground", "Background only (small, far away)", "Nur Hintergrund (klein, weit weg)"},
	{"LayerForeground", "Foreground only (large, close)", "Nur Vordergrund (groß, nah)"},
	{"LayerSplit", "Layer Split (%)", "Ebenen-Grenze (%)"},
	{"GroupFade", "Smooth Start", "Sanftes Einsetzen"},
	{"FadeIn", "Fade-In Duration (s)", "Einblenddauer (s)"},
	{"StartFromTop", "Snow starts falling from the top", "Schnee beginnt oben zu fallen"},
	{"GroupAvoid", "Avoid Area", "Bereich aussparen"},
	{"AvoidTarget", "Area", "Bereich"},
	{"AvoidTargetSource", "Follow a source (e.g. webcam)", "Einer Quelle folgen (z. B. Webcam)"},
	{"AvoidTargetManual", "Manual rectangle", "Manuelles Rechteck"},
	{"AvoidSource", "Source", "Quelle"},
	{"SelectSource", "- choose a source -", "- Quelle wählen -"},
	{"AvoidX", "X", "X"},
	{"AvoidY", "Y", "Y"},
	{"AvoidWidth", "Width", "Breite"},
	{"AvoidHeight", "Height", "Höhe"},
	{"AvoidPadding", "Padding (px)", "Abstand (px)"},
	{"AvoidBehavior", "Behavior", "Verhalten"},
	{"AvoidRepel", "Flakes drift around it", "Flocken weichen seitlich aus"},
	{"AvoidHide", "Flakes vanish behind it", "Flocken verschwinden dahinter"},
	{"AvoidLand", "Flakes land on top and melt", "Flocken landen darauf und schmelzen"},
	{"AvoidStrength", "Repel Strength", "Ausweich-Stärke"},
	{"HotkeyStart", "Snow Overlay: Start snowfall", "Snow Overlay: Schneefall starten"},
	{"HotkeyStop", "Snow Overlay: Stop snowfall (flakes fall out)", "Snow Overlay: Schneefall stoppen (Flocken fallen aus)"},
	{"GroupCredits", "Credits", "Credits"},
	{"Credits", "All rights reserved · by unkn0wn1337", "Alle Rechte vorbehalten · by unkn0wn1337"},
	{"OpenWebsite", "Open unkn0wn1337.de", "unkn0wn1337.de öffnen"},
};

static bool use_german = false;

void obs_module_set_locale(const char *locale)
{
	use_german = locale && strncmp(locale, "de", 2) == 0;
}

void obs_module_free_locale(void) {}

bool obs_module_get_string(const char *lookup_string, const char **translated_string)
{
	for (size_t i = 0; i < sizeof(texts) / sizeof(texts[0]); i++) {
		if (strcmp(texts[i].key, lookup_string) == 0) {
			*translated_string = use_german ? texts[i].de : texts[i].en;
			return true;
		}
	}
	return false;
}

const char *obs_module_text(const char *lookup_string)
{
	const char *result = lookup_string;
	obs_module_get_string(lookup_string, &result);
	return result;
}

const char *obs_module_name(void)
{
	return "OBS Snow Overlay";
}

const char *obs_module_description(void)
{
	return "Snow particle overlay by unkn0wn1337 - https://unkn0wn1337.de/";
}

bool obs_module_load(void)
{
	obs_register_source(&snow_source_info);
	blog(LOG_INFO, "[obs-snow-overlay] loaded");
	return true;
}
