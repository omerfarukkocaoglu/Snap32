#pragma once
const char *taskAt(int d, int n) {
  switch (d) {
  case 0: {
    static const char *const t[] = {""};
    return t[n % 1];
  }
  case 1: {
    static const char *const t[] = {
        "Iki golge, tek kare",    "Ilk kim gulecek?",       "Ayni renkte iki sey",
        "En sevdigin gulus",      "Bana baktigin bir an",   "Birbirinizin elleri",
        "Bir yansimada ikiniz",   "Iki fincan yan yana",    "Gozlerin kapali gul",
        "Bizi anlatan bir detay", "Ona bir cicek bul",      "Ayni anda ziplayin",
        "Goz goze bes saniye",    "En komik suratiniz",     "Sarilirken bir kare",
        "Onun sectigi manzara",   "Kulaktan kulaga sir",    "Yan yana ayakkabilar",
        "Ruzgarda saclari",       "Birinizden kalp",        "Bulusma yeriniz",
        "Birlikte bir yansima",   "Hafif bulanik bir dans", "Gunun favori ani",
        "Ikinize bir not",        "Ellerinizle cerceve",    "Pencereden bakarken",
        "Onun sevdigi renk",      "Bir lokmayi paylasin",   "Iki kucuk siluet",
        "Bir kalp bulut ara",     "Yanaktan bir opucuk",    "Gunun en sicak isigi",
        "Bana bir kelime yaz",    "El ele yuruyun",         "Son poz ikinizin"};
    return t[n % 36];
  }
  case 2: {
    static const char *const t[] = {"Album kapagi olun", "Takim pozu",          "Ciddi kalmayi dene",
                                    "Herkes ayni yone",  "Bir objeyle poz ver", "Anlik bir kahkaha",
                                    "Ters isikta grup",  "Bir arkadasin tarzi", "Hepiniz el sallayin",
                                    "Kucuk bir kutlama", "Ayni hareketi yapin", "Gunun en komik ani"};
    return t[n % 12];
  }
  case 3: {
    static const char *const t[] = {"Ilk durak",         "Yolun kivrimi",    "Bir kartpostal bul",
                                    "Gezinin rengi",     "Bilet ve manzara", "Tabelanin hikayesi",
                                    "Bir sehir silueti", "Uzakta bir arac",  "Yeni bir lezzet",
                                    "Kaldirim deseni",   "Donus yolu",       "Geziden bir hatira"};
    return t[n % 12];
  }
  case 4: {
    static const char *const t[] = {
        "Sari bir ayrinti",   "Bir kedi bul",      "Kapi numarasi",  "Golgeler ve cizgiler",
        "Bir dukkan vitrini", "Durakta beklerken", "Eski bir duvar", "Karsilikli pencereler",
        "Bisiklet tekeri",    "Sehrin isiklari",   "Yerde yansima",  "Kirmizi bir tabela"};
    return t[n % 12];
  }
  case 5: {
    static const char *const t[] = {"Bir yaprak damari",     "Suyun yansimasi",      "Yesilin uc tonu",
                                    "Ruzgarda bir dal",      "Dalda bir kus",        "Gokteki sekiller",
                                    "Yerde minik bir dunya", "Bir cicegin rengi",    "Ters isikta agac",
                                    "Bir ufuk cizgisi",      "Bulutlarin arasindan", "Gun batimi"};
    return t[n % 12];
  }
  default:
    return "";
  }
}
