/* SPDX-License-Identifier: GPL-2.0-only AND BSD-2-Clause */
/* OV5647 settings for Allwinner's image library (libAWIspApi) on the A733.
 *
 * The library has no OV5647 settings and borrows the OV13850's. This replaces
 * them in the running program's memory; the library's files don't change.
 * Call ov5647_isp_settings() after VIDIOC_S_FMT and before CreateAWIspApi().
 * Works in C and C++. Link with -ldl on older systems, and define _GNU_SOURCE.
 *
 * The white balance points, colour matrices and lens shading are converted from
 * the OV5647 calibration in libcamera, src/ipa/rpi/vc4/data/ov5647.json:
 *
 * Copyright (C) 2019-2020 Raspberry Pi Ltd
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 *    this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */
#ifndef OV5647_ISP_H
#define OV5647_ISP_H
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

/* White of each light source as the sensor sees it: red, green, blue
 * (256 = 1), and its temperature in kelvin. */
static const int ov5647_lights[7][4] = {
	{ 263, 256, 115, 2500 },
	{ 242, 256, 131, 2800 },
	{ 229, 256, 143, 3200 },
	{ 201, 256, 174, 4000 },
	{ 181, 256, 204, 5000 },
	{ 167, 256, 231, 6500 },
	{ 162, 256, 243, 7500 },
};
/* Colour matrices for 2800, 4000 and 6500 K (256 = 1). */
static const short ov5647_ccm[3][9] = {
	{ 482, -67, -159, -163, 541, -122, -35, -255, 546 },
	{ 509, -119, -134, -140, 513, -117, -29, -188, 473 },
	{ 540, -143, -141, -126, 526, -144, -35, -151, 442 },
};
/* Lens shading for red, green and blue: gain (1024 = 1) on a 16x16 grid. These
 * are libcamera's 5000 K values, used for every light: they were the closest
 * match to the tested camera, even under a warm lamp. */
static const unsigned short ov5647_shading[3][16][16] = {
	{
		{ 1901, 1825, 1690, 1570, 1455, 1360, 1316, 1299, 1299, 1311, 1347, 1419, 1520, 1640, 1778, 1858 },
		{ 1858, 1765, 1629, 1508, 1393, 1308, 1255, 1236, 1234, 1251, 1296, 1364, 1463, 1580, 1716, 1821 },
		{ 1812, 1709, 1570, 1443, 1336, 1254, 1198, 1177, 1173, 1194, 1241, 1309, 1404, 1520, 1659, 1774 },
		{ 1771, 1659, 1514, 1382, 1282, 1201, 1147, 1124, 1119, 1142, 1188, 1257, 1349, 1466, 1608, 1728 },
		{ 1746, 1615, 1469, 1337, 1232, 1158, 1107, 1082, 1079, 1103, 1149, 1210, 1301, 1423, 1569, 1700 },
		{ 1734, 1589, 1440, 1306, 1199, 1122, 1082, 1055, 1054, 1075, 1116, 1179, 1271, 1397, 1544, 1685 },
		{ 1727, 1572, 1420, 1285, 1177, 1099, 1059, 1038, 1036, 1054, 1092, 1159, 1252, 1379, 1527, 1678 },
		{ 1726, 1563, 1409, 1274, 1164, 1086, 1042, 1030, 1026, 1041, 1079, 1147, 1244, 1369, 1517, 1675 },
		{ 1726, 1565, 1408, 1273, 1163, 1086, 1044, 1028, 1027, 1038, 1078, 1147, 1244, 1371, 1519, 1675 },
		{ 1729, 1576, 1416, 1283, 1173, 1101, 1058, 1037, 1035, 1054, 1093, 1159, 1256, 1382, 1529, 1679 },
		{ 1739, 1596, 1436, 1303, 1196, 1125, 1080, 1056, 1055, 1077, 1118, 1183, 1278, 1404, 1549, 1689 },
		{ 1756, 1624, 1468, 1336, 1233, 1155, 1110, 1085, 1086, 1103, 1153, 1221, 1312, 1436, 1580, 1706 },
		{ 1784, 1663, 1511, 1382, 1276, 1200, 1154, 1130, 1130, 1149, 1196, 1271, 1361, 1483, 1625, 1739 },
		{ 1828, 1709, 1564, 1433, 1326, 1253, 1205, 1184, 1184, 1204, 1249, 1326, 1418, 1538, 1678, 1792 },
		{ 1872, 1762, 1621, 1487, 1379, 1306, 1260, 1243, 1243, 1262, 1306, 1384, 1480, 1599, 1739, 1844 },
		{ 1902, 1826, 1677, 1546, 1432, 1354, 1316, 1307, 1307, 1318, 1361, 1442, 1543, 1666, 1809, 1883 },
	},
	{
		{ 1657, 1593, 1491, 1403, 1320, 1255, 1218, 1203, 1203, 1209, 1234, 1283, 1354, 1442, 1553, 1617 },
		{ 1620, 1549, 1447, 1360, 1278, 1221, 1183, 1165, 1161, 1173, 1201, 1246, 1313, 1399, 1504, 1590 },
		{ 1585, 1510, 1407, 1317, 1241, 1183, 1146, 1128, 1123, 1136, 1166, 1209, 1276, 1359, 1461, 1555 },
		{ 1555, 1476, 1371, 1277, 1206, 1146, 1112, 1094, 1089, 1102, 1132, 1175, 1241, 1323, 1426, 1518 },
		{ 1537, 1448, 1342, 1246, 1171, 1118, 1084, 1066, 1063, 1076, 1105, 1149, 1210, 1295, 1398, 1495 },
		{ 1528, 1428, 1321, 1225, 1148, 1095, 1065, 1048, 1047, 1057, 1084, 1129, 1190, 1277, 1380, 1485 },
		{ 1523, 1416, 1308, 1211, 1132, 1079, 1049, 1036, 1034, 1045, 1070, 1116, 1179, 1265, 1369, 1481 },
		{ 1522, 1411, 1301, 1204, 1124, 1069, 1039, 1029, 1026, 1038, 1063, 1111, 1175, 1259, 1364, 1480 },
		{ 1522, 1413, 1301, 1203, 1123, 1069, 1040, 1027, 1027, 1036, 1063, 1111, 1176, 1261, 1365, 1480 },
		{ 1525, 1422, 1309, 1210, 1129, 1076, 1046, 1034, 1033, 1045, 1072, 1120, 1186, 1271, 1373, 1484 },
		{ 1532, 1436, 1324, 1224, 1142, 1089, 1059, 1045, 1044, 1059, 1089, 1136, 1202, 1287, 1388, 1492 },
		{ 1546, 1456, 1344, 1245, 1164, 1108, 1078, 1060, 1061, 1077, 1112, 1160, 1225, 1310, 1411, 1506 },
		{ 1569, 1483, 1371, 1275, 1193, 1137, 1104, 1086, 1088, 1105, 1140, 1193, 1258, 1343, 1442, 1531 },
		{ 1607, 1518, 1407, 1310, 1228, 1173, 1137, 1121, 1122, 1140, 1178, 1233, 1301, 1384, 1484, 1571 },
		{ 1644, 1561, 1449, 1348, 1266, 1210, 1174, 1161, 1162, 1179, 1218, 1276, 1348, 1433, 1536, 1612 },
		{ 1671, 1615, 1493, 1388, 1305, 1245, 1214, 1206, 1206, 1220, 1257, 1320, 1396, 1492, 1597, 1644 },
	},
	{
		{ 1680, 1623, 1524, 1440, 1361, 1304, 1273, 1259, 1259, 1265, 1288, 1330, 1395, 1479, 1583, 1647 },
		{ 1645, 1580, 1483, 1399, 1325, 1277, 1244, 1229, 1226, 1235, 1260, 1299, 1358, 1439, 1537, 1619 },
		{ 1612, 1545, 1446, 1362, 1294, 1246, 1215, 1201, 1196, 1208, 1231, 1267, 1326, 1401, 1498, 1586 },
		{ 1585, 1515, 1414, 1328, 1266, 1216, 1189, 1176, 1171, 1184, 1205, 1238, 1297, 1366, 1465, 1554 },
		{ 1566, 1487, 1387, 1301, 1239, 1194, 1169, 1155, 1152, 1164, 1184, 1219, 1268, 1340, 1438, 1534 },
		{ 1557, 1467, 1367, 1284, 1221, 1177, 1154, 1143, 1140, 1147, 1170, 1204, 1252, 1323, 1420, 1524 },
		{ 1551, 1454, 1354, 1271, 1208, 1164, 1142, 1133, 1131, 1136, 1159, 1194, 1242, 1312, 1407, 1519 },
		{ 1550, 1449, 1347, 1264, 1200, 1155, 1132, 1126, 1123, 1131, 1152, 1188, 1238, 1307, 1400, 1518 },
		{ 1549, 1448, 1344, 1262, 1198, 1154, 1131, 1122, 1122, 1124, 1147, 1187, 1237, 1308, 1401, 1514 },
		{ 1550, 1453, 1348, 1265, 1201, 1156, 1133, 1124, 1121, 1130, 1151, 1192, 1244, 1315, 1406, 1514 },
		{ 1554, 1463, 1358, 1274, 1208, 1162, 1140, 1128, 1126, 1139, 1161, 1201, 1256, 1326, 1418, 1519 },
		{ 1563, 1478, 1374, 1288, 1220, 1175, 1153, 1137, 1138, 1149, 1179, 1216, 1273, 1344, 1438, 1529 },
		{ 1581, 1502, 1396, 1309, 1239, 1195, 1171, 1155, 1157, 1168, 1199, 1243, 1301, 1372, 1467, 1550 },
		{ 1614, 1531, 1428, 1336, 1264, 1221, 1193, 1179, 1181, 1194, 1226, 1277, 1335, 1410, 1505, 1588 },
		{ 1647, 1570, 1465, 1367, 1293, 1249, 1219, 1209, 1209, 1224, 1258, 1313, 1375, 1456, 1553, 1628 },
		{ 1671, 1622, 1506, 1405, 1325, 1275, 1252, 1245, 1245, 1258, 1295, 1348, 1421, 1510, 1613, 1661 },
	},
};
/* Exposure: longest and shortest time as 1/n s, gain range (256 = 1x), iris.
 * The borrowed table stops at 1/10 s and 15.6x. This one stops at 1/20 s and
 * 62.5x. All six rows must be filled, or the gain drops to 1x. */
static const int ov5647_exposure[6][6] = {
	{ 18000, 30, 256, 256, 266, 266 }, { 30, 30, 256, 1024, 266, 266 },
	{ 30, 20, 1024, 1024, 266, 266 }, { 20, 20, 1024, 2048, 266, 266 },
	{ 20, 20, 2048, 4096, 266, 266 }, { 20, 20, 4096, 16000, 266, 266 },
};

/* The shading grid covers half the picture with 8 cells and mirrors them. */
static void ov5647_cells(char *to, int half)
{
	unsigned short c[11] = { 0 };

	for (int i = 0; i < 8; i++)
		c[i] = half * (i + 1) / 8 - half * i / 8;
	memcpy(to, c, sizeof(c));
}

/* Returns how many settings blocks were changed. 0 means the library stores its
 * settings differently from the tested version, and nothing was changed. */
static int ov5647_isp_settings(int width, int height)
{
	/* Offsets inside the blocks of the tested library version. */
	enum {
		SIZE_3A = 2724, LIGHTS = 980, LIGHT_COUNT = 974,
		SIZE_TUNING = 99440, CELL_W = 18728, CELL_H = 18750,
		SHADING_TEMPS = 18772, SHADING = 18784, CCM = 84362, CCM_TEMPS = 84434,
		SIZE_ISO = 13996,
	};
	static const char *const names[] = { "ov13850_mipi", "ov13850_mipi_video", "ov13850_mipi_capture" };
	static const int old_exposure[4] = { 18000, 30, 256, 256 };
	static const int old_light[8] = { 278, 256, 63, 256, 256, 256, 9, 1900 };
	static const short ccm_temps[3] = { 2800, 4000, 6500 };
	static const short shading_temps[6] = { 2200, 2800, 4000, 5500, 6500, 7500 };
	static const short old_black[12] = { 1024, 1024, 1024, 1024, 0, 0, 0, 0, -16, -16, -16, -16 };
	/* 16 is the sensor's own black level, but it turned dark areas green. */
	static const short black[4] = { -10, -10, -10, -10 };
	int exposure = 0, colour = 0;

	for (unsigned k = 0; k < sizeof(names) / sizeof(names[0]); k++) {
		char n[80];
		snprintf(n, sizeof(n), "%s_isp_3a_settings", names[k]);
		char *a = (char *)dlsym(RTLD_DEFAULT, n);
		snprintf(n, sizeof(n), "%s_isp_tuning_settings", names[k]);
		char *t = (char *)dlsym(RTLD_DEFAULT, n);
		snprintf(n, sizeof(n), "%s_isp_iso_settings", names[k]);
		char *s = (char *)dlsym(RTLD_DEFAULT, n);

		for (int i = 0; a && i + (int)sizeof(ov5647_exposure) <= SIZE_3A; i += 4)
			if (!memcmp(a + i, old_exposure, sizeof(old_exposure))) {
				memcpy(a + i, ov5647_exposure, sizeof(ov5647_exposure));
				i += sizeof(ov5647_exposure) - 4;
				exposure++;
			}

		/* Change the colours only if everything is where it should be. */
		if (!a || !t || !s || a[LIGHT_COUNT] != 9 ||
		    memcmp(a + LIGHTS, old_light, sizeof(old_light)) ||
		    memcmp(t + CCM_TEMPS, ccm_temps, sizeof(ccm_temps)) ||
		    memcmp(t + SHADING_TEMPS, shading_temps, sizeof(shading_temps)))
			continue;
		for (int i = 0; i < 7; i++) {
			const int *l = ov5647_lights[i];
			int p[10] = { l[0], l[1], l[2], 256, 256, 256, 20, l[3], i < 5 ? 22 : 33, 95 };
			memcpy(a + LIGHTS + i * sizeof(p), p, sizeof(p));
		}
		a[LIGHT_COUNT] = 7;
		for (int i = 0; i < 3; i++)
			memcpy(t + CCM + 24 * i, ov5647_ccm[i], sizeof(ov5647_ccm[i]));
		ov5647_cells(t + CELL_W, width / 2);
		ov5647_cells(t + CELL_H, height / 2);
		for (int i = 0; i < 6; i++)
			for (int c = 0; c < 3; c++)
				for (int r = 0; r < 16; r++)
					memcpy(t + SHADING + 44 * (22 * (3 * i + c) + r), ov5647_shading[c][r], 32);
		for (int i = 0; i + (int)sizeof(old_black) <= SIZE_ISO; i += 2)
			if (!memcmp(s + i, old_black, sizeof(old_black)))
				memcpy(s + i + 16, black, sizeof(black));
		colour++;
	}
	printf("  OV5647 settings: exposure tables %d, colour sets %d\n", exposure, colour);
	if (!exposure) printf("  dim rooms will look dark\n");
	if (!colour) printf("  colours will be wrong\n");
	return exposure + colour;
}
#endif
