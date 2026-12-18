"""Intégration Ravelli Dual 9 : détection du module et alerte s'il n'est plus joignable.

Les ~84 entités (état, thermostat, consigne, puissance, chronos, compteurs, alarmes…) sont créées par le module
lui-même grâce à la découverte MQTT de Home Assistant. Cette intégration ajoute la configuration guidée,
la détection automatique et un avertissement dans « Réparations » quand le module est hors ligne.
"""
from __future__ import annotations

from homeassistant.components import mqtt
from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant, callback
from homeassistant.exceptions import ConfigEntryNotReady
from homeassistant.helpers import issue_registry as ir

from .const import CONF_BASE_TOPIC, DOMAIN, ISSUE_MODULE_HORS_LIGNE


async def async_setup_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """Surveille <base>/status (« online » / « offline », message retenu et testament MQTT du module)."""
    if not await mqtt.async_wait_for_mqtt_client(hass):
        raise ConfigEntryNotReady("MQTT n'est pas disponible")

    base = entry.data[CONF_BASE_TOPIC]

    @callback
    def _statut(message: mqtt.ReceiveMessage) -> None:
        if message.payload == "online":
            ir.async_delete_issue(hass, DOMAIN, ISSUE_MODULE_HORS_LIGNE)
        elif message.payload == "offline":
            ir.async_create_issue(
                hass,
                DOMAIN,
                ISSUE_MODULE_HORS_LIGNE,
                is_fixable=False,
                severity=ir.IssueSeverity.WARNING,
                translation_key=ISSUE_MODULE_HORS_LIGNE,
            )

    entry.async_on_unload(await mqtt.async_subscribe(hass, f"{base}/status", _statut))
    entry.async_on_unload(lambda: ir.async_delete_issue(hass, DOMAIN, ISSUE_MODULE_HORS_LIGNE))
    return True


async def async_unload_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """Les abonnements sont retirés par async_on_unload."""
    return True
