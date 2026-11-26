// Sample files for test_newformats.cpp. Kept in a separate header because moc (Qt 6.8) fails to parse
// multi-line raw string literals in the file containing the Q_OBJECT test class.
#pragma once

namespace samples {

inline const char* kGxTrackKml = R"(<?xml version="1.0" encoding="UTF-8"?>
<kml xmlns="http://www.opengis.net/kml/2.2" xmlns:gx="http://www.google.com/kml/ext/2.2">
<Document>
  <Schema id="schema"><gx:SimpleArrayField name="heartrate" type="int"/></Schema>
  <Placemark><name>Line</name>
    <LineString><coordinates>18.0,59.0,10 18.001,59.001,11</coordinates></LineString>
  </Placemark>
  <Placemark><name>Track</name>
    <gx:MultiTrack>
      <gx:Track>
        <when>2020-05-01T10:00:00Z</when>
        <when>2020-05-01T10:00:05Z</when>
        <when>2020-05-01T12:00:10+02:00</when>
        <gx:coord>18.0 59.0 10</gx:coord>
        <gx:coord>18.0001 59.0001 11.5</gx:coord>
        <gx:coord>18.0002 59.0002 12</gx:coord>
        <ExtendedData><SchemaData schemaUrl="#schema">
          <gx:SimpleArrayData name="heartrate"><gx:value>120</gx:value><gx:value>125</gx:value><gx:value>130</gx:value></gx:SimpleArrayData>
        </SchemaData></ExtendedData>
      </gx:Track>
      <gx:Track>
        <when>2020-05-01T10:05:00Z</when>
        <when>2020-05-01T10:05:05Z</when>
        <gx:coord>18.001 59.001 20</gx:coord>
        <gx:coord>18.002 59.002 21</gx:coord>
      </gx:Track>
    </gx:MultiTrack>
  </Placemark>
</Document>
</kml>
)";

inline const char* kNoTimesKml = R"(<kml xmlns="http://www.opengis.net/kml/2.2"><Placemark>
  <LineString><coordinates>18.0,59.0 18.001,59.001</coordinates></LineString></Placemark></kml>)";

inline const char* kEmptyKml = R"(<kml xmlns="http://www.opengis.net/kml/2.2"><Document/></kml>)";

inline const char* kPointsKml = R"(<kml xmlns="http://www.opengis.net/kml/2.2"><Document><Folder>
  <Placemark><TimeStamp><when>2020-05-01T10:00:10Z</when></TimeStamp><Point><coordinates>18.1,59.1,5</coordinates></Point></Placemark>
  <Placemark><TimeStamp><when>2020-05-01T10:00:00Z</when></TimeStamp><Point><coordinates>18.0,59.0,4</coordinates></Point></Placemark>
  </Folder></Document></kml>)";

inline const char* kTimeSpanKml = R"(<kml xmlns="http://www.opengis.net/kml/2.2"><Placemark>
  <TimeSpan><begin>2020-05-01T10:00:00Z</begin><end>2020-05-01T10:00:30Z</end></TimeSpan>
  <LineString><coordinates>18.0,59.0 18.0,59.001 18.0,59.003</coordinates></LineString></Placemark></kml>)";

inline const char* kSml = R"(<?xml version="1.0" encoding="utf-8"?>
<sml xmlns="http://www.suunto.com/schemas/sml">
  <DeviceLog>
    <Header><DateTime>2015-06-01T10:00:00</DateTime><Duration>10</Duration></Header>
    <Samples>
      <Sample><UTC>2015-06-01T08:00:00.000Z</UTC><Time>0</Time><HR>2</HR><Altitude>100</Altitude><SampleType>periodic</SampleType></Sample>
      <Sample><UTC>2015-06-01T08:00:01.000Z</UTC><Time>1</Time><Latitude>1.03</Latitude><Longitude>0.3141</Longitude><GPSAltitude>90</GPSAltitude><SampleType>gps-base</SampleType></Sample>
      <Sample><Time>5</Time><Events><Lap><Type>Manual</Type><Duration>5</Duration></Lap></Events></Sample>
      <Sample><UTC>2015-06-01T08:00:10.000Z</UTC><Time>10</Time><HR>2.5</HR><SampleType>periodic</SampleType></Sample>
      <Sample><UTC>2015-06-01T08:00:10.000Z</UTC><Time>10</Time><Latitude>1.0301</Latitude><Longitude>0.3142</Longitude><SampleType>gps-small</SampleType></Sample>
      <Sample><Time>11</Time><Events><Pause><State>True</State></Pause></Events></Sample>
      <Sample><Time>20</Time><Events><Pause><State>False</State></Pause></Events></Sample>
      <Sample><Time>21</Time><Latitude>1.0302</Latitude><Longitude>0.3143</Longitude></Sample>
      <Sample><Time>22</Time><Latitude>1.0303</Latitude><Longitude>0.3144</Longitude></Sample>
    </Samples>
  </DeviceLog>
</sml>
)";

// Movescount-style XML without HR samples but with R-R data; the <Data> content is appended by the test.
inline const char* kMovescountXmlHead = R"(<?xml version="1.0"?><Move><Header><DateTime>2015-06-01T08:00:00Z</DateTime></Header><Samples>
  <Sample><Time>2</Time><Latitude>1.03</Latitude><Longitude>0.3141</Longitude></Sample>
  <Sample><Time>4</Time><Latitude>1.0301</Latitude><Longitude>0.3142</Longitude></Sample>
  </Samples><R-R><Data>)";

inline const char* kPwx = R"(<?xml version="1.0" encoding="UTF-8"?>
<pwx xmlns="http://www.peaksware.com/PWX/1/0" version="1.0">
  <workout>
    <athlete><name>Test</name></athlete>
    <sportType>Run</sportType>
    <time>2016-03-01T09:00:00Z</time>
    <summarydata><beginning>0</beginning><duration>20</duration></summarydata>
    <segment><name>Lap 1</name><summarydata><beginning>0</beginning><duration>10</duration></summarydata></segment>
    <segment><name>Lap 2</name><summarydata><beginning>10</beginning><duration>10</duration></summarydata></segment>
    <sample><timeoffset>0</timeoffset><hr>110</hr><lat>59.0</lat><lon>18.0</lon><alt>10</alt></sample>
    <sample><timeoffset>5</timeoffset><lat>59.0001</lat><lon>18.0001</lon><alt>11</alt></sample>
    <sample><timeoffset>7</timeoffset><hr>130</hr></sample>
    <sample><timeoffset>10</timeoffset><hr>140</hr><lat>59.0002</lat><lon>18.0002</lon></sample>
    <sample><timeoffset>15.5</timeoffset><hr>145</hr><lat>59.0003</lat><lon>18.0003</lon><alt>13</alt></sample>
    <sample><timeoffset>20</timeoffset><hr>150</hr><lat>59.0004</lat><lon>18.0004</lon><alt>14</alt></sample>
  </workout>
</pwx>
)";

}  // namespace samples
