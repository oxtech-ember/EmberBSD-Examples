#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Run wifi.c with a model of the control socket of wpa_supplicant."""
import argparse
import os
from pathlib import Path
import socket
import subprocess
import tempfile
import threading

HERE = Path(__file__).resolve().parent
DRIVER = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "wifi.h"
static uint64_t now = 1000;
static void run(int ms) {
    for (const uint64_t end = now + ms; now < end; now += 100) (void)wifi_work(now);
}
static const struct wifi_network *find(const char *name) {
    for (size_t i = 0; i < wifi.count; i++)
        if (wifi.networks[i].length == strlen(name) &&
            memcmp(wifi.networks[i].ssid, name, strlen(name)) == 0)
            return &wifi.networks[i];
    return NULL;
}
int main(int argc, char **argv) {
    char label[33];
    (void)argv;
    if (argc > 1) {
        /* Without the list of the known networks no attempt starts. */
        const struct wifi_network n = { .ssid = "x", .length = 1 };
        wifi_join(&n, "", now);
        assert(wifi.join == WIFI_REFUSED);
        return 0;
    }
    wifi_status();
    assert(wifi.available && wifi.connected && !strcmp(wifi.name, "old"));
    wifi_scan(now); run(6000);
    assert(!wifi.scanning && wifi.count == 6);
    for (size_t i = 1; i < wifi.count; i++)
        assert(wifi.networks[i - 1].signal >= wifi.networks[i].signal);
    assert(find("two")->signal == -50 && find("two")->security == WIFI_WPA2);
    assert(find("open")->security == WIFI_OPEN);
    assert(find("office")->security == WIFI_OTHER);
    wifi_label(find("a\nb"), label); assert(!strcmp(label, "a?b"));
    const struct wifi_network six = *find("six"), two = *find("two");
    /* Refused: the new network goes away and the old ones come back. */
    wifi_join(&six, "wrong password", now); run(26000);
    assert(wifi.join == WIFI_REFUSED && wifi_remember() == -1);
    /* The program ends during an attempt. */
    wifi_join(&six, "wrong password", now); run(2000); wifi_stop();
    assert(wifi.join == WIFI_REFUSED);
    /* Nobody waits for the result. */
    wifi_join(&two, "12345678", now); wifi_forget_request();
    assert(wifi.join == WIFI_JOINING); run(3000);
    assert(wifi.join == WIFI_IDLE && wifi_remember() == -1);
    wifi_join(&six, "a\"b #\\ c", now); run(3000);
    assert(wifi.join == WIFI_JOINED && wifi_remember() == 0);
    assert(wifi.join == WIFI_IDLE);
    return 0;
}
'''
RESULTS = 'bssid / frequency / signal level / flags / ssid\n' + ''.join(
    f'02:00:00:00:00:00\t2412\t{level}\t{flags}\t{name}\n'
    for level, flags, name in (
        (-70, '[WPA2-PSK-CCMP][ESS]', 'two'),
        (-50, '[WPA2-PSK-CCMP][ESS]', 'two'),
        (-60, '[WPA2-SAE-CCMP][ESS]', 'six'),
        (-65, '[ESS]', 'open'),
        (-80, '[WPA2-EAP-CCMP][ESS]', 'office'),
        (-81, '[ESS]', 'a\\nb'),
        (-82, '[ESS]', ''), (-83, '[ESS]', '\\x00\\x00'),
        (-84, '[ESS]', 'x' * 33), (-85, '[ESS]', 'bad\\q'),
        (-99, '[ESS]', 'x' * 32)))


class Supplicant(threading.Thread):
    def __init__(self, path):
        super().__init__(daemon=True)
        self.socket = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
        self.socket.bind(path)
        # The owner disabled network 1.
        self.networks = {0: {'on': True}, 1: {'on': False}}
        self.current = 0
        self.log = []
        self.busy = False

    def answer(self, text):
        word = text.split(' ', 3)
        if text == 'STATUS':
            bad = 'wrong' in str(self.networks[self.current])
            name = 'old' if self.current == 0 else 'new'
            state = 'SCANNING' if bad else 'COMPLETED'
            return f'ssid={name}\nid={self.current}\nwpa_state={state}\n'
        if text == 'SCAN_RESULTS':
            return RESULTS
        if text == 'LIST_NETWORKS' and self.busy:
            return 'FAIL\n'
        if text == 'LIST_NETWORKS':
            return 'network id / ssid / bssid / flags\n' + ''.join(
                f'{i}\t[DISABLED]\tany\t{"" if n["on"] else "[DISABLED]"}\n'
                for i, n in self.networks.items())
        if text == 'ADD_NETWORK':
            number = max(self.networks) + 1
            self.networks[number] = {'on': False}
            return f'{number}\n'
        if word[0] == 'SET_NETWORK':
            self.networks[int(word[1])][word[2]] = word[3]
        elif word[0] == 'SELECT_NETWORK':
            self.current = int(word[1])
            for i, n in self.networks.items():
                n['on'] = i == self.current
        elif word[0] == 'ENABLE_NETWORK':
            self.networks[int(word[1])]['on'] = True
        elif word[0] == 'REMOVE_NETWORK':
            del self.networks[int(word[1])]
            self.current = 0
            self.log.append({i: n['on'] for i, n in self.networks.items()})
        elif text == 'REASSOCIATE':
            self.log.append({i: n['on'] for i, n in self.networks.items()})
        return 'OK\n'

    def run(self):
        while True:
            text, peer = self.socket.recvfrom(4096)
            self.socket.sendto(self.answer(text.decode()).encode(), peer)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cc', default='cc')
    cc = parser.parse_args().cc
    # The name of a socket is short, so do not use a long TMPDIR.
    with tempfile.TemporaryDirectory(dir='/tmp') as directory:
        work = Path(directory)
        config = work / 'conf'
        config.write_text('# keep\nnetwork={\n    ssid="old"\n}\n')
        config.chmod(0o600)
        (work / 'driver.c').write_text(DRIVER)
        (work / 'compat.h').write_text(
            '#include <string.h>\n'
            '#include <sys/socket.h>\n'
            '#ifndef SOCK_CLOEXEC\n#define SOCK_CLOEXEC 0\n#endif\n'
            '#define explicit_memset(p, c, n) memset(p, c, n)\n'
            '#if !defined(__APPLE__) && !defined(__NetBSD__)\n'
            'static inline char *strnstr(const char *s, const char *f, size_t n)'
            '\n{\n\tfor (; n >= strlen(f); s++, n--)\n'
            '\t\tif (memcmp(s, f, strlen(f)) == 0)\n\t\t\treturn (char *)s;\n'
            '\treturn NULL;\n}\n#endif\n')
        subprocess.run([
            cc, '-std=gnu11', '-Wall', '-Wextra', '-Werror', '-g',
            '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
            '-include', work / 'compat.h', f'-I{HERE}',
            f'-DWIFI_CONTROL="{work}/wpa"', f'-DWIFI_CONFIG="{config}"',
            f'-DWIFI_OWN="{work}/own"', HERE / 'wifi.c', work / 'driver.c',
            '-o', work / 'test'], check=True)
        model = Supplicant(str(work / 'wpa'))
        model.start()
        subprocess.run([work / 'test'], check=True, timeout=60)
        before = str((model.networks, model.current, model.log))
        model.busy = True
        subprocess.run([work / 'test', 'busy'], check=True, timeout=60)
        assert before == str((model.networks, model.current, model.log))
        # After each refusal the owner's choice is as before.
        assert model.log[1] == model.log[3] == {0: True, 1: False}, model.log
        assert model.networks[1]['on'] is False
        assert config.read_text() == (
            '# keep\nnetwork={\n    ssid="old"\n}\n\nnetwork={\n'
            '    ssid=736978\n    key_mgmt=SAE\n    ieee80211w=2\n'
            '    sae_password="a"b #\\ c"\n}\n')
        assert config.stat().st_mode & 0o777 == 0o600
        # No temporary file and no socket of the program stays.
        assert not [name for name in os.listdir(work)
                    if name.startswith(('conf.', 'own'))]
    print('PASS wifi: scan, join, rollback and configuration')


if __name__ == '__main__':
    main()
