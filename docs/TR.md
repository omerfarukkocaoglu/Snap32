# Snap32 • Kullanım kılavuzu

[English](../README.md) · [Montaj](https://omerfarukkocaoglu.github.io/Snap32/mechanical/R69_Montaj.html) · [Telefon demosu](https://omerfarukkocaoglu.github.io/Snap32/firmware/demo.html)

**[İnteraktif tanıtımı aç · TR / EN](https://omerfarukkocaoglu.github.io/Snap32/Snap32.html)**

Çevrimdışı kullanım için [ZIP dosyasını indir](https://github.com/omerfarukkocaoglu/Snap32/archive/refs/heads/main.zip) ve arşivden çıkardığın Snap32.html dosyasını aç.


![Snap32](../assets/angle.webp)

Snap32’yi telefon olmadan kullanabilirsin. Kadrajı arka ekranda görür, üstteki tek tuşla çekim yaparsın. Telefon arayüzünü kullanacağın zaman Wi-Fi’yi açarsın. HTML dosyalarını indirdikten sonra tarayıcıda aç.

## Hangi sürümü kullanıyorum?

| Sürüm | Durum | Erişim |
|---|---|---|
| **Snap32 4.5 Lite · Kararlı** | Fotoğraflardaki prototipte microSD olmadan çekim, LCD’de fotoğraf görüntüleme ve yerel Wi-Fi erişimi çalıştı. | Yalnızca prototipte. Bu sürümün kaynak kodu ve kurulum dosyası yayımlanmadı. |
| **Snap32 Preview · Deneysel** | [Bilgisayar testleri ve ESP32 derlemesi geçti](https://github.com/omerfarukkocaoglu/Snap32/actions/runs/51932043471). Yeni LCD sürücüsü ve üç yük profili cihazda henüz denenmedi. | [Kaynak kodu ve derleme kılavuzu](../firmware/README.md) |

Depodaki ZIP ve telefon demosu Preview sürümüne ait. Aşağıdaki tuş süreleri de Preview için geçerli.

## İlk çekim

Prototip şu ana kadar microSD olmadan kullanıldı. Kartla kayıt, oynatma ve kurtarma fiziksel cihazda henüz denenmedi. Kartı deneyeceksen cihaz kapalıyken tak. Açılışta tuşu bırak. Ekran uyuyorsa önce bir kez basıp uyandır. Normal dijital çekimde tuş hareketleri şöyle çalışır.

| Hareket | İşlev |
|---|---|
| Tek basış | Fotoğraf çek |
| Çift basış | Seçili zamanlayıcıyla çek |
| Üç basış | Ayarlanan seri çekimi başlat |
| 2 saniye tutup bırak | Menüyü aç veya seçimi uygula |
| 5 saniye tutup bırak | Wi-Fi aç veya kapat |
| 8 saniye veya daha uzun tutup bırak | Uyku komutu |

Menüde tek basış ileri, çift basış geri gider. **Yuk** ikinci satırdır. Üzerindeyken her 2 saniyelik basış profili değiştirir. Üç kez basarak ayarlardan çık. Ekranda görünen **Dusuk / Orta / Yuksek** seçenekleri sırasıyla 900 / 400 / 150 ms bekler. Kadraj gecikiyorsa yükselt, durağan sahnelerde düşür. Hareket algılamanın örnekleme aralığı da değişir.

## Telefon ve kayıt

Normal açılışta Wi-Fi kapalıdır. Açınca Snap32 ağına kendi derlemene ait AP_PASSWORD ile bağlan. Telefonda internet olmadan bağlı kalmayı seç ve tarayıcıda http://192.168.4.1 adresini aç. OTA_PASSWORD güncelleme için ayrıdır. Kart olmadan RAM’de kalan görüntü güç kesilince kaybolur.

Analog modda filmi sarmak için yaklaşık 1 saniye bas. Duraklatılan otomatik çekim sorusu görünürse çift basış devam eder, üç basış iptal eder. Bu sırada normal çekim kısayolları değişir.

## Sürüm notu

Bu ön sürüm MobilKamera 4.1 kaynağından türetildi. 4.5 Lite ile aynı yazılım değildir. Yeni ayarlar ayrı bir kayıt alanında tutuluyor. Çalışan cihazını güncellemeden önce mevcut yazılımını ve SD kartını yedekle. [Derleme](../firmware/README.md) ve [kontrol listesi](checks.md).

## Lisans

Özgün yazılım ve testler [MIT](../LICENSE), mekanik tasarımlar, baskı dosyaları, fotoğraflar ve kılavuzlar [CC BY 4.0](../LICENSE-CC-BY-4.0.txt) kapsamında paylaşılıyor. Tasarım için Snap32 ve Ömer Faruk Kocaoğlu adlarını, kaynak ve lisans bağlantılarını belirt. Yaptığın değişiklikleri açıkla.
