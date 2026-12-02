#!/usr/bin/env python3
"""
Automatické měření přípojky přes ČTÚ NetTest (nettest.cz) v headless Chromiu.
Výsledek (datum, čas, download, upload, ping) připíše do CSV.

Instalace (Raspberry Pi OS 64-bit):
    sudo apt install -y python3-venv
    python3 -m venv ~/nettest-venv
    ~/nettest-venv/bin/pip install playwright
    ~/nettest-venv/bin/playwright install --with-deps chromium

Ruční spuštění (první běh doporučuji s kontrolou výstupu):
    ~/nettest-venv/bin/python ~/nettest_mereni.py
"""

import csv
import re
import sys
from datetime import datetime
from pathlib import Path

from playwright.sync_api import sync_playwright, TimeoutError as PWTimeout

URL = "https://nettest.cz/cs/Test"
VYSTUP = Path.home() / "nettest_vysledky.csv"
DEBUG_DIR = Path.home() / "nettest_debug"
MAX_DOBA_TESTU_MS = 4 * 60 * 1000  # test běžně trvá do 1 min, rezerva

# Popisky, pod kterými může stránka výsledky ukazovat (CZ i EN varianty)
VZORY = {
    "download": r"(?:Download|Stahování)",
    "upload": r"(?:Upload|Nahrávání|Odesílání)",
    "ping": r"(?:Ping|Odezva)",
}
CISLO = r"([0-9]+(?:[.,][0-9]+)?)"


def najdi_hodnotu(text: str, popisek: str) -> float | None:
    """Najde první číslo, které na stránce následuje po popisku."""
    m = re.search(popisek + r"[^0-9]{0,40}" + CISLO, text, re.IGNORECASE)
    return float(m.group(1).replace(",", ".")) if m else None


def potvrd_souhlas(page) -> None:
    """Při první návštěvě může nettest chtít souhlas s podmínkami."""
    for text in ["Souhlasím", "Přijmout", "Přijímám", "Rozumím", "I agree", "Accept"]:
        tlacitko = page.get_by_role("button", name=re.compile(text, re.I))
        if tlacitko.count() > 0 and tlacitko.first.is_visible():
            tlacitko.first.click()
            page.wait_for_timeout(1000)


def zmer() -> dict:
    with sync_playwright() as p:
        browser = p.chromium.launch(headless=True)
        # perzistentní profil by šel přes launch_persistent_context; pro test stačí čistý
        page = browser.new_page()
        page.goto(URL, wait_until="networkidle", timeout=60_000)
        potvrd_souhlas(page)

        # Pokud test nezačne sám, zkusíme kliknout na spouštěcí tlačítko
        start = page.get_by_role("button", name=re.compile(r"Spustit|Start", re.I))
        if start.count() > 0 and start.first.is_visible():
            start.first.click()

        # Po dokončení přesměruje na stránku s výsledkem (/Result...)
        try:
            page.wait_for_url(re.compile(r"/Result", re.I), timeout=MAX_DOBA_TESTU_MS)
        except PWTimeout:
            pass  # zkusíme výsledky přečíst i tak
        page.wait_for_timeout(3000)

        text = page.inner_text("body")
        vysledek = {k: najdi_hodnotu(text, v) for k, v in VZORY.items()}
        vysledek["url"] = page.url

        if None in (vysledek["download"], vysledek["upload"], vysledek["ping"]):
            DEBUG_DIR.mkdir(exist_ok=True)
            stamp = datetime.now().strftime("%Y%m%d_%H%M%S")
            page.screenshot(path=str(DEBUG_DIR / f"{stamp}.png"), full_page=True)
            (DEBUG_DIR / f"{stamp}.txt").write_text(text, encoding="utf-8")
            print(f"Nepodařilo se přečíst všechny hodnoty, viz {DEBUG_DIR}", file=sys.stderr)

        browser.close()
        return vysledek


def main() -> None:
    ted = datetime.now()
    try:
        v = zmer()
    except Exception as e:  # síť spadla, stránka se nenačetla...
        v = {"download": None, "upload": None, "ping": None, "url": f"CHYBA: {e}"}

    novy = not VYSTUP.exists()
    with VYSTUP.open("a", newline="", encoding="utf-8") as f:
        w = csv.writer(f, delimiter=";")
        if novy:
            w.writerow(["datum", "cas", "upload_Mbps", "download_Mbps", "rtt_ms", "url"])
        w.writerow([
            ted.strftime("%d.%m.%Y"), ted.strftime("%H:%M"),
            v["upload"], v["download"], v["ping"], v["url"],
        ])
    print(v)


if __name__ == "__main__":
    main()