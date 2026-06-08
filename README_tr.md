# STM32 Observer Gösterge Paneli

Bu klasör, STM32F429I-DISC1 kartından gelen çalışma zamanı metriklerini bilgisayar tarafında alıp tarayıcıda canlı izlemek için hazırlanmış dış gösterge paneli katmanıdır.

Bu proje Biosys için hazırlanmıştır.

Temel akış:

```text
STM32 gömülü yazılımı
  -> USART1 / ST-LINK sanal COM bağlantı noktası veya SWO/ITM
  -> observer/metrics_dashboard.py
  -> REST + WebSocket
  -> Tarayıcı gösterge paneli
```

Gösterge paneli tek bir metrik tipine bağlı değildir. Bugünkü `video_metrics` JSON çıktı formatını okur; yarın `thermal_metrics`, `power_metrics`, `dma2d_metrics` gibi yeni sayısal alanlar gelirse bunları otomatik olarak metrik listesine ve grafik seçimine ekler.

Önemli ayrım: `observer_stm32.c/.h` bir **ölçüm toplayıcısı değildir**. Bu dosyalar uygulamanın verdiği değerleri JSON/TELM olarak kodlar ve UART'a yazar. CPU, FPS, işleme süresi, SRAM, SDRAM, heap ve stack değerleri hedef projenin kendi kodundan okunup `ObserverMetric` listesine eklenmelidir.

Bu STM32F429I-DISCO kurulumundaki gerçek video/CPU/bellek ölçümleri `src/app_observer.c`, `hal_stm_lvgl/tft/tft.c`, `LinkerScript.ld` ve `observer/firmware/observer_video_metrics.*` zincirindedir; yalnızca `observer_stm32.c/.h` dosyalarını başka projeye kopyalamak bu toplayıcı kodunu taşımaz. Hedef gömülü yazılım yalnızca `fps` gönderiyorsa gösterge panelinde yalnızca FPS görünmesi beklenen davranıştır.

Bu depoda gösterge panelini besleyen tam kaynak haritası şöyledir:

| Gösterge paneli verisi | Gerçek kaynak | Not |
| --- | --- | --- |
| `actual_fps`, `cpu_load_percent`, `render_time_avg_us`, `avg_render_ms`, `max_render_ms`, `min_render_ms`, `jitter_ms`, `render_load_percent`, `deadline_miss_count`, `deadline_miss_percent`, `dropped_frames_total`, `dropped_frames_1s`, `dropped_frames_per_sec` | `src/app_observer.c` -> `AppObserver_LvTaskHandler()`, `AppObserver_SendSnapshot()` + `hal_stm_lvgl/tft/tft.c` izleme geri çağrısı | Kare sayacı, DWT/döngü sayacı ve kare son tarih hesabından gelir. |
| `internal_ram_percent`, `internal_ram_used_bytes`, `internal_ram_total_bytes` | `src/app_observer.c` -> `AppObserver_SetMemoryMetrics()` | `_end`, `_estack`, `_sccmram`, `_eccmram`, `_sbrk(0)` ve MSP okunur. |
| `sdram_percent`, `sdram_used_bytes`, `sdram_total_bytes` | `src/app_observer.c` -> `ObserverVideoMetricsSnapshot_ComputeSdramFromFramebuffer()` | Kare arabelleği boyutu SDRAM kullanımını belirler. |
| `flash_percent`, `flash_used_bytes`, `flash_total_bytes` | `src/app_observer.c` -> `ObserverVideoMetricsSnapshot_ComputeFlash()` + `LinkerScript.ld` | Bağlayıcı içindeki `__flash_*` sembolleri gerekir. |
| `seq`, `uptime_ms`, `ms`, `scene`, `width`, `height`, `target_fps`, `frame_count`, `frame_count_total` | `src/app_observer.c` -> `ObserverVideoMetricsSnapshot_SetIdentity()` ve `ObserverVideoMetricsSnapshot_SendSample()` | Gösterge panelinin örnek bilgileri ve uygulamaya özel üst veri alanlarıdır. |

Bu akışın `main.c` tarafındaki temiz bağlantı noktası bu kadar küçüktür:

```c
AppObserver_Init();

while (1)
{
  HAL_Delay(3);
  AppObserver_LvTaskHandler();
}
```

Observer durumu, UART başlatma, DWT ölçümü, bellek/flash hesapları ve anlık görüntü gönderimi `main.c` yerine `src/app_observer.c` içinde tutulur.

`framebuffer_*` ve `uart_tx_dropped` gibi alanlar bu kurulumda JSON `video_metrics` anlık görüntüsü içinde de gönderilir. Daha kompakt ve CRC'li aktarım istenirse aynı anlık görüntü yardımcısı `Observer_SendTelemetryV1()` yoluna da bağlanabilir.

Bu hesaplamaların taşınabilir sürümü `observer/firmware/observer_video_metrics.h` ve `observer/firmware/observer_video_metrics.c` içindedir. Bu ikili, yukarıdaki zamanlama/bellek/kare arabelleği/flash/taşıma alanlarını tek bir anlık görüntü üzerinden `Observer_SendSample()` veya `Observer_SendTelemetryV1()` ile gönderecek şekilde tasarlanmıştır.

## Paket Yapısı

```text
observer/
  metrics_dashboard.py              Bilgisayar köprüsü + web gösterge paneli
  requirements.txt                  Bilgisayar tarafındaki isteğe bağlı Python bağımlılığı
  firmware/
    observer_stm32.h                STM32 projesine eklenecek genel API
    observer_stm32.c                STM32 HAL UART/TELM/JSON gönderim katmanı
    observer_stm32_config_template.h
    observer_video_metrics.h        Tam video/anlık görüntü toplayıcı yardımcıları
    observer_video_metrics.c
    app_observer_stm32f429_disco.h  Temiz main.c bağlantı noktaları için proje uyarlayıcı şablonu
    app_observer_stm32f429_disco.c
    example_video_metrics_app.c     Tam anlık görüntü toplayıcı kullanım örneği
    example_observer_app.c          CubeIDE entegrasyon örneği
```

## Kurulum ve Yapılandırma Kılavuzları

Observer'ı STM32 projelerinize entegre etmek ve çalıştırmak için iki ana kılavuz sunuyoruz:

1. **Genel STM32 Entegrasyon Kılavuzu**: [observer_setup.md](observer_setup.md)
   * CubeIDE kullanarak **herhangi bir** STM32 projesine Observer katmanını eklemek için adım adım kılavuz.
   * Observer'ı diğer STM32 modellerine ve özel kartlara uyarlamak için bir şablon görevi görür.
2. **STM32F429 Discovery Referans Kurulumu**: [stm32f429_disco_install.md](stm32f429_disco_install.md)
   * **STM32F429I-DISC1** kartı için özel olarak hazırlanmış kurulum notları.
   * Bu proje, belirtilen STM32 modelinde çalışacak şekilde yapılandırılmıştır. Diğer STM32 modellerine kurulum yaparken referans bir örnek/uygulama olarak kullanılabilir.

Depoya özel senkronizasyon için yükleme betiğini de kullanabilirsiniz: [install_stm32f429_disco.sh](install_stm32f429_disco.sh).

## Hızlı Başlatma

Donanım olmadan tanıtım verisiyle çalıştır:

```bash
python3 observer/metrics_dashboard.py --source demo --port 8765
```

Sonra tarayıcıda aç:

```text
http://127.0.0.1:8765
```

STM32F429I-DISC1 üzerindeki ST-LINK sanal COM bağlantı noktası için:

```bash
python3 -m pip install -r observer/requirements.txt
python3 observer/metrics_dashboard.py --source serial --serial-port auto --baud 115200
```

Kartın görüldüğünü ve gömülü yazılımın gerçekten metrik bastığını hızlıca doğrula:

```bash
python3 observer/metrics_dashboard.py --list-serial-ports
python3 observer/metrics_dashboard.py --probe-serial 5 --serial-port auto --baud 115200
```

`--probe-serial` çıktısında `bytes_rx` artıyor ve `messages_rx` 0'dan büyükse STM32 -> ST-LINK sanal COM bağlantı noktası -> observer çözümleyici hattı çalışıyor demektir. `bytes_rx=0` ise karta yüklenen gömülü yazılımı, video tanıtımının çalıştığını, bağlantı noktasını ve baud değerini kontrol et. `bytes_rx` artıp `messages_rx=0` kalıyorsa baud veya gömülü yazılım çıktı formatı uyuşmuyor olabilir.

Sorgulama sonucundaki `ids=` alanı gömülü yazılımdan alınabilen metrikleri listeler. `ids=fps` görülüyorsa sorun gösterge paneli çiziminde değil, hedef projenin yalnızca FPS üretmesindedir.

Bağlantı noktasını elle vermek için:

```bash
python3 observer/metrics_dashboard.py --source serial --serial-port /dev/cu.usbmodemXXXX --baud 115200
python3 observer/metrics_dashboard.py --source serial --serial-port COM5 --baud 115200
```

Mevcut SWO/ITM akışını okumak için:

```bash
python3 observer/metrics_dashboard.py --source stlink
```

Bir komutun standart çıktı akışını kaynak yapmak için:

```bash
python3 observer/metrics_dashboard.py --source cmd --cmd "your_metric_command"
```

## Uç Noktalar

```text
GET  /                  Gösterge paneli arayüzü
GET  /api/latest        Son normalleştirilmiş örnek
GET  /api/history       Son örnek geçmişi
GET  /api/health        Köprü ve taşıma durumu
GET  /api/metrics       Son örnekteki metrik listesi
WS   /ws/metrics        Canlı örnek akışı
GET  /events            SSE yedek akışı
```

## Kabul Edilen Veri Formatları

### 1. Düz JSON/NDJSON

Gömülü yazılım veya bir test komutu satır satır JSON basabilir:

```json
{"type":"video_metrics","seq":42,"uptime_ms":12000,"actual_fps":59.7,"cpu_load_percent":28.4,"flash_used_bytes":286720,"flash_total_bytes":2097152}
```

### 2. İç içe metrik zarfı

Yeni metrik aileleri için `metrics` alanı kullanılabilir:

```json
{
  "type": "thermal_metrics",
  "seq": 43,
  "uptime_ms": 12100,
  "metrics": {
    "temperature": {
      "mcu_c": 41.5,
      "board_c": 38.2
    },
    "power": {
      "vdda_mv": 3294
    }
  }
}
```

Bu alanlar gösterge paneli tarafında `temperature.mcu_c`, `temperature.board_c`, `power.vdda_mv` olarak görünür. Sayısal olmayan alanlar üst veri sayılır ve grafik listesine girmez.

### 3. İkili TELM v1

`observer/architecture.md` içindeki `TELM` çerçeve tasarımı da desteklenir:

```text
magic/version/type/payload_len/seq/uptime_ms/payload/crc16
```

Çözümleyici CRC16-CCITT kontrolü yapar; sıra boşluğu olursa `dropped_packets` sayacını artırır.

## Yeni Metrik Eklemek

Gösterge paneli tarafında kod değiştirmeden yeni metrik eklemek için gömülü yazılım çıktısına yeni sayısal alan eklemek yeterlidir.

Örnek:

```json
{"type":"dma2d_metrics","seq":10,"uptime_ms":5000,"metrics":{"dma2d":{"fill_rate_mp_s":24.8,"jobs_total":192}}}
```

Arayüz bu metrikleri otomatik olarak:

- Son metrik listesine ekler.
- Uygunsa dinamik kart olarak gösterir.
- Grafik seçim menüsüne koyar.
- `/api/latest` ve `/api/history` yanıtlarına dahil eder.

Aynı seri kaynaktan farklı paketlerde gelen metrikler son bilinen değerleriyle birleştirilir. Yine de en sağlam entegrasyon, bir ölçüm anına ait CPU/FPS/bellek değerlerini tek `Observer_SendSample()` çağrısı ile tam anlık görüntü olarak göndermektir.

## Notlar

- ST-LINK sanal COM hattı STM32 tarafında USART1 PA9/PA10 üzerinden gelir.
- İlk prototip için 115200 baud yeterlidir; daha sık telemetri için 460800 veya 921600 denenebilir.
- Sürekli telemetri için gömülü yazılım tarafında engelleyici `printf` yerine halka tampon + DMA TX tercih edilmelidir.
- Gösterge paneli STM32 flash belleğine günlük yazmaz. İstenirse bilgisayar tarafında NDJSON günlüğü tutulur:

```bash
python3 observer/metrics_dashboard.py --source serial --log-file observer/session.ndjson
```
