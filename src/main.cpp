// AIRSPACE — a local, passive Remote ID instrument for LilyGO T-Dongle-S3.
// BLE advertisements and Wi-Fi management frames are observed only; this
// firmware never transmits, joins an AP, deauthenticates, or contacts cloud.

#include <Arduino.h>
#include <SPI.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <math.h>
#include <string.h>

#define PIN_CS 4
#define PIN_MOSI 3
#define PIN_SCLK 5
#define PIN_DC 2
#define PIN_RST 1
#define PIN_BL 38
#define PIN_LED_DI 40
#define PIN_LED_CI 39
#define PIN_BTN 0
#ifndef AIRSPACE_FLIP
#define AIRSPACE_FLIP 0
#endif

static const int W = 160, H = 80;
static const int XOFF = 1, YOFF = 26;
static uint16_t fb[W * H];
static uint32_t frameNo = 0;
static SPIClass tft(FSPI);
static const SPISettings tftCfg(27000000, MSBFIRST, SPI_MODE0);

static void cmd(uint8_t c, const uint8_t* d = nullptr, size_t n = 0) {
  tft.beginTransaction(tftCfg); digitalWrite(PIN_CS, LOW); digitalWrite(PIN_DC, LOW); tft.write(c);
  if (n) { digitalWrite(PIN_DC, HIGH); tft.writeBytes(d, n); }
  digitalWrite(PIN_CS, HIGH); tft.endTransaction();
}
static void tftInit() {
  pinMode(PIN_CS, OUTPUT); digitalWrite(PIN_CS, HIGH); pinMode(PIN_DC, OUTPUT); pinMode(PIN_RST, OUTPUT);
  tft.begin(PIN_SCLK, -1, PIN_MOSI, -1); digitalWrite(PIN_RST, HIGH); delay(5); digitalWrite(PIN_RST, LOW); delay(20); digitalWrite(PIN_RST, HIGH); delay(150);
  cmd(0x01); delay(150); cmd(0x11); delay(255);
  { const uint8_t d[] = {1,44,45}; cmd(0xB1,d,3); cmd(0xB2,d,3); }
  { const uint8_t d[] = {1,44,45,1,44,45}; cmd(0xB3,d,6); }
  { const uint8_t d[] = {7}; cmd(0xB4,d,1); } { const uint8_t d[] = {0xA2,2,0x84}; cmd(0xC0,d,3); }
  { const uint8_t d[] = {0xC5}; cmd(0xC1,d,1); } { const uint8_t d[] = {0x0A,0}; cmd(0xC2,d,2); }
  { const uint8_t d[] = {0x8A,0x2A}; cmd(0xC3,d,2); } { const uint8_t d[] = {0x8A,0xEE}; cmd(0xC4,d,2); }
  { const uint8_t d[] = {0x0E}; cmd(0xC5,d,1); } cmd(0x21);
  { const uint8_t d[] = {(uint8_t)((AIRSPACE_FLIP ? 0x60 : 0xA0) | 8)}; cmd(0x36,d,1); }
  { const uint8_t d[] = {5}; cmd(0x3A,d,1); } cmd(0x13); delay(10); cmd(0x29); delay(100);
}
static void push() {
  const uint8_t ca[] = {0,XOFF,0,(uint8_t)(XOFF+W-1)}, ra[] = {0,YOFF,0,(uint8_t)(YOFF+H-1)};
  cmd(0x2A,ca,4); cmd(0x2B,ra,4); cmd(0x2C,(const uint8_t*)fb,sizeof(fb));
}
static inline uint16_t rgb(uint8_t r,uint8_t g,uint8_t b) { uint16_t c=((r&248)<<8)|((g&252)<<3)|(b>>3); return (c>>8)|(c<<8); }
static void clear(uint16_t c=0) { for (auto &p:fb) p=c; }
static void px(int x,int y,uint16_t c) { if(x>=0&&x<W&&y>=0&&y<H) fb[y*W+x]=c; }
static void line(int x0,int y0,int x1,int y1,uint16_t c) { int dx=abs(x1-x0),sx=x0<x1?1:-1,dy=-abs(y1-y0),sy=y0<y1?1:-1,e=dx+dy; for(;;){px(x0,y0,c);if(x0==x1&&y0==y1)break;int e2=2*e;if(e2>=dy){e+=dy;x0+=sx;}if(e2<=dx){e+=dx;y0+=sy;}} }
static void rect(int x,int y,int w,int h,uint16_t c) { line(x,y,x+w-1,y,c);line(x,y+h-1,x+w-1,y+h-1,c);line(x,y,x,y+h-1,c);line(x+w-1,y,x+w-1,y+h-1,c); }
static void fill(int x,int y,int w,int h,uint16_t c) { for(int j=0;j<h;j++)for(int i=0;i<w;i++)px(x+i,y+j,c); }
static void circle(int cx,int cy,int r,uint16_t c) { int x=-r,y=0,e=2-2*r; do{px(cx-x,cy+y,c);px(cx-y,cy-x,c);px(cx+x,cy-y,c);px(cx+y,cy+x,c);r=e;if(r<=y)e+=++y*2+1;if(r>x||e>y)e+=++x*2+1;}while(x<0); }

// Minimal 5x7 glyph set: enough for a legible instrument HUD.
static const uint8_t font[][5] = {
  {0,0,0,0,0},{0x7E,0x09,0x09,0x7E,0},{0x7F,0x49,0x49,0x36,0},{0x3E,0x41,0x41,0x22,0},{0x7F,0x41,0x41,0x3E,0},{0x7F,0x49,0x49,0x41,0},{0x7F,0x09,0x09,0x01,0},{0x3E,0x41,0x49,0x7A,0},{0x7F,0x08,0x08,0x7F,0},{0x41,0x7F,0x41,0,0},{0x20,0x40,0x41,0x3F,0},{0x7F,0x08,0x14,0x63,0},{0x7F,0x40,0x40,0x40,0},{0x7F,0x06,0x18,0x06,0x7F},{0x7F,0x06,0x18,0x60,0x7F},{0x3E,0x41,0x41,0x3E,0},{0x7F,0x09,0x09,0x06,0},{0x3E,0x41,0x61,0x7E,0},{0x7F,0x09,0x19,0x66,0},{0x26,0x49,0x49,0x32,0},{0x01,0x7F,0x01,0x01,0},{0x3F,0x40,0x40,0x3F,0},{0x1F,0x60,0x60,0x1F,0},{0x7F,0x30,0x0C,0x30,0x7F},{0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07,},{0x61,0x51,0x49,0x45,0x43},{0x3E,0x45,0x49,0x51,0x3E},{0x00,0x36,0x36,0,0},{0x08,0x08,0x08,0x08,0},{0,0,0,0x60,0x60},{0x40,0x20,0x10,0x08,0x04}
};
static void text(int x,int y,const char* s,uint16_t c=rgb(245,220,220)) { for(;*s;s++,x+=6){char ch=*s;int k=(ch>='A'&&ch<='Z')?ch-'A'+1:(ch>='0'&&ch<='9')?ch-'0'+27:(ch==' ')?0:(ch=='.')?28:(ch==':')?29:(ch=='-')?30:(ch=='/')?31:0;for(int i=0;i<5;i++)for(int j=0;j<7;j++)if(font[k][i]&(1<<j))px(x+i,y+j,c);} }
static void textf(int x,int y,uint16_t c,const char* fmt,...) { char b[40];va_list a;va_start(a,fmt);vsnprintf(b,sizeof(b),fmt,a);va_end(a);text(x,y,b,c); }

struct Track { bool used=false; uint64_t source=0; char label[21]=""; float lat=0,lon=0,alt=0,spd=0,dir=0,opLat=0,opLon=0; float histLat[6]={},histLon[6]={}; uint8_t histN=0; bool locValid=false,opValid=false; int rssi=-127; uint32_t last=0,seen=0; };
static Track tracks[12]; static volatile uint32_t packets=0; static int selected=0, page=0; static uint32_t lastLog=0;
static volatile uint32_t alertUntil=0;
static portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
static inline int32_t le32(const uint8_t* p){return (int32_t)p[0]|((int32_t)p[1]<<8)|((int32_t)p[2]<<16)|((int32_t)p[3]<<24);}
static inline uint16_t u16(const uint8_t* p){return (uint16_t)p[0]|((uint16_t)p[1]<<8);}
static uint64_t hashSource(const char* s){uint64_t h=1469598103934665603ULL;for(;*s;s++){if(*s!=':')h=(h^((uint8_t)*s))*1099511628211ULL;}return h;}
static Track* findTrack(uint64_t source){for(auto &t:tracks)if(t.used&&t.source==source)return &t;for(auto &t:tracks)if(!t.used){t.used=true;t.source=source;t.seen=millis();strcpy(t.label,"RID SOURCE");return &t;}return nullptr;}
static bool validCoord(float lat,float lon){return isfinite(lat)&&isfinite(lon)&&lat>=-90&&lat<=90&&lon>=-180&&lon<=180&&(lat!=0||lon!=0);}
static void updateMsg(const uint8_t* d,int n,uint64_t source,int rssi,uint32_t now) {
  if(n<25)return; uint8_t typ=d[0]>>4; if(typ!=0&&typ!=1&&typ!=4)return; Track* t=findTrack(source);if(!t)return;
  if(typ==0){for(int i=0;i<20;i++){uint8_t c=d[2+i];t->label[i]=(c>=32&&c<=126)?(char)c:' ';}t->label[20]=0;}
  else if(typ==1){
    float lat=le32(d+5)/1e7f,lon=le32(d+9)/1e7f;
    if(!validCoord(lat,lon))return;
    if(t->locValid){uint8_t ntrail=min<uint8_t>(t->histN,5);for(int i=ntrail;i>0;i--){t->histLat[i]=t->histLat[i-1];t->histLon[i]=t->histLon[i-1];}t->histLat[0]=t->lat;t->histLon[0]=t->lon;t->histN=min<uint8_t>(ntrail+1,6);}
    t->lat=lat;t->lon=lon;t->alt=u16(d+13)*0.5f-1000.0f;bool mult=d[1]&1;t->spd=mult?d[3]*0.75f+255*0.25f:d[3]*0.25f;t->dir=(d[2]+((d[1]&2)?180:0))%360;t->locValid=true;
  } else if(typ==4){float lat=le32(d+2)/1e7f,lon=le32(d+6)/1e7f;if(validCoord(lat,lon)){t->opLat=lat;t->opLon=lon;t->opValid=true;}}
  else return;
  t->rssi=rssi;t->last=now;t->seen++;packets++;alertUntil=now+1400;
}
static void parseMessage(const uint8_t* d,size_t n,uint64_t source,int rssi){if(n<25)return;uint8_t typ=d[0]>>4,ver=d[0]&0x0F;if(typ>5||ver>2)return;updateMsg(d,25,source,rssi,millis());}
static void parsePayload(const uint8_t* d,size_t n,uint64_t source,int rssi){
  if(n>=27&&d[0]==0x0D){parseMessage(d+2,25,source,rssi);return;}
  if(n>=3&&((d[0]>>4)==0x0F)&&d[1]==25&&d[2]>0&&d[2]<=9&&(size_t)(3+25*d[2])<=n){for(uint8_t i=0;i<d[2];i++)parseMessage(d+3+25*i,25,source,rssi);return;}
  if(n>=25&&((d[0]>>4)<=5))parseMessage(d,25,source,rssi);
}
class ScanCB: public BLEAdvertisedDeviceCallbacks { void onResult(BLEAdvertisedDevice dev) override { if(!dev.haveServiceData()||dev.getServiceDataUUIDCount()==0||!(dev.getServiceDataUUID()==BLEUUID((uint16_t)0xFFFA)))return; String s=dev.getServiceData();if(s.length())parsePayload((const uint8_t*)s.c_str(),s.length(),hashSource(dev.getAddress().toString().c_str()),dev.getRSSI()); } };
static void wifiSniff(void* buf,wifi_promiscuous_pkt_type_t type) { if(type!=WIFI_PKT_MGMT)return;auto* p=(wifi_promiscuous_pkt_t*)buf;const uint8_t* b=p->payload;int len=p->rx_ctrl.sig_len;if(len<36||b[0]!=0x80)return;uint64_t source=0;for(int i=0;i<6;i++)source=(source<<8)|b[10+i];for(int i=36;i+2<len;){int l=b[i+1];if(i+2+l>len)break;if(b[i]==0xDD&&l>=4&&b[i+2]==0xFA&&b[i+3]==0x0B&&b[i+4]==0xBC&&b[i+5]==0x0D)parsePayload(b+i+6,l-4,source,p->rx_ctrl.rssi);i+=2+l;} }
static BLEScan* bleScan;
static void startRadios(){ WiFi.mode(WIFI_STA);esp_wifi_set_promiscuous(true);esp_wifi_set_promiscuous_rx_cb(&wifiSniff);BLEDevice::init("AIRSPACE");bleScan=BLEDevice::getScan();bleScan->setAdvertisedDeviceCallbacks(new ScanCB(),true);bleScan->setActiveScan(false);bleScan->setInterval(80);bleScan->setWindow(40); }

static float refLat=0,refLon=0; static bool haveRef=false;
static void drawTrack(const Track& t,int x,int y,bool hi){
  uint16_t glow=hi?rgb(115,10,12):rgb(48,5,7), c=hi?rgb(255,48,32):rgb(190,20,20);
  if(hi){circle(x,y,7,glow);line(x-9,y,x-5,y,c);line(x+5,y,x+9,y,c);line(x,y-9,x,y-5,c);line(x,y+5,x,y+9,c);}
  circle(x,y,hi?3:2,c);fill(x-1,y-1,2,2,rgb(255,220,210));
}
static void drawMap(){
  const uint16_t deep=rgb(18,2,4), dim=rgb(42,4,7), muted=rgb(135,18,20), white=rgb(245,220,220), red=rgb(255,48,32);
  clear(rgb(0,0,0));
  for(int x=8;x<W;x+=16)line(x,16,x,68,deep); for(int y=20;y<69;y+=12)line(3,y,156,y,deep);
  rect(2,15,156,54,dim); line(3,16,18,16,red); line(142,68,157,68,red);
  int count=0,pending=0; for(auto &t:tracks)if(t.used&&millis()-t.last<12000){
    if(!t.locValid)pending++;
    if(t.locValid){if(!haveRef){refLat=t.lat;refLon=t.lon;haveRef=true;}float dx=(t.lon-refLon)*75000,dy=(t.lat-refLat)*-111000;int x=80+(int)dx,y=42+(int)dy;if(x<6)x=6;if(x>153)x=153;if(y<18)y=18;if(y>66)y=66;
      for(int i=0;i<t.histN;i++){int tx=80+(int)((t.histLon[i]-refLon)*75000),ty=42+(int)((t.histLat[i]-refLat)*-111000);if(tx>=6&&tx<=153&&ty>=18&&ty<=66)line(tx,ty,tx,ty,muted);}
      drawTrack(t,x,y,count==selected);
    } count++;
  }
  line(77,42,83,42,dim);line(80,39,80,45,dim);
  text(4,3,"AIRSPACE",red);textf(112,3,muted,"%02d LIVE",count);if(pending)text(4,71,"ID ONLY",muted);else text(4,71,"MAP // RELATIVE",muted);text(119,71,"AUTO",white);
}
static void drawDetail(){
  const uint16_t dim=rgb(70,7,9), muted=rgb(145,20,22), white=rgb(245,220,220), red=rgb(255,48,32);
  clear(rgb(0,0,0));Track* t=nullptr;int n=0;for(auto &q:tracks)if(q.used&&millis()-q.last<12000){if(n++==selected)t=&q;}
  text(4,3,"RID // DETAIL",red);textf(132,3,muted,"%02d",selected+1);line(3,12,157,12,dim);
  if(!t){text(4,30,"WAITING FOR RID",muted);text(4,71,"AUTO // 07 SEC",white);return;}
  text(4,16,t->label,white);textf(117,16,muted,"%d",t->rssi);line(3,24,157,24,dim);
  text(4,28,"RSSI",muted);int rw=(t->rssi+100)*115/100;if(rw<2)rw=2;if(rw>112)rw=112;fill(34,29,rw,4,red);
  if(t->locValid){textf(4,39,white,"ALT %4.0FM",t->alt);textf(74,39,white,"SPD %3.1F",t->spd);textf(4,48,white,"HDG %3.0F",t->dir);textf(74,48,muted,"MSG %02lu",(unsigned long)t->seen);textf(4,58,muted,"LAT %+.4f",t->lat);textf(4,67,muted,"LON %+.4f",t->lon);}else{text(4,44,"ID ONLY // NO LOCATION",muted);textf(4,58,muted,"MSG %02lu",(unsigned long)t->seen);}
  if(t->opValid)textf(88,67,muted,"OP %+.2f",t->opLat);else text(88,67,"OP PENDING",muted);
}
static void draw(){int live=0;for(auto&t:tracks)if(t.used&&millis()-t.last<12000)live++;if(page==0)drawMap();else drawDetail();push();}
static void logCsv(){if(millis()-lastLog<1000)return;lastLog=millis();for(auto&t:tracks)if(t.used&&millis()-t.last<12000)Serial.printf("RID,%lu,%s,%.7f,%.7f,%.1f,%.1f,%.1f,%.7f,%.7f,%d\n",(unsigned long)millis(),t.label,t.lat,t.lon,t.alt,t.spd,t.dir,t.opLat,t.opLon,t.rssi);}
static void led(uint8_t r,uint8_t g,uint8_t b){pinMode(PIN_LED_DI,OUTPUT);pinMode(PIN_LED_CI,OUTPUT);for(int i=0;i<32;i++){digitalWrite(PIN_LED_DI,LOW);digitalWrite(PIN_LED_CI,HIGH);digitalWrite(PIN_LED_CI,LOW);}for(uint8_t v:{uint8_t(0xE0|8),b,g,r})for(int i=7;i>=0;i--){digitalWrite(PIN_LED_DI,(v>>i)&1);digitalWrite(PIN_LED_CI,HIGH);digitalWrite(PIN_LED_CI,LOW);}}
static void bootScreen(const char* phase,uint16_t c){clear(rgb(0,0,0));text(3,3,"AIRSPACE",c);text(3,16,"REMOTE ID",rgb(220,35,30));rect(2,29,156,22,c);text(8,37,phase,c);push();}
void setup(){Serial.begin(115200);delay(80);pinMode(PIN_BTN,INPUT_PULLUP);pinMode(PIN_BL,OUTPUT);digitalWrite(PIN_BL,LOW);tftInit();bootScreen("DISPLAY OK",rgb(255,45,30));Serial.println("AIRSPACE,DISPLAY_OK");delay(180);bootScreen("STARTING RADIO",rgb(220,25,25));Serial.println("AIRSPACE,RADIO_START");startRadios();bootScreen("LISTENING",rgb(255,55,40));led(0,0,0);Serial.println("AIRSPACE,READY,passive BLE+WiFi Remote ID observer");Serial.println("RID,ms,basic_id,lat,lon,alt_m,speed_mps,heading,operator_lat,operator_lon,rssi");delay(300);}
void loop(){static bool was=1;static uint32_t flipAt=0;uint32_t now=millis();bool pressed=digitalRead(PIN_BTN);if(!flipAt)flipAt=now+7000;if(was&&!pressed){page^=1;selected=0;flipAt=now+7000;}was=pressed;if((int32_t)(now-flipAt)>=0){page^=1;selected=0;flipAt=now+7000;}if(bleScan){bleScan->start(1,false);bleScan->clearResults();}draw();logCsv();if((int32_t)(alertUntil-now)>0){bool phase=((now/220)&1)!=0;led(phase?0:90,0,phase?90:0);}else led(0,0,0);delay(25);}
