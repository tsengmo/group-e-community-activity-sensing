import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { handleSensorAlarm, draftVolunteerVisitReport, buildEGroupHtml } from '../src/t12CommunityMonitor.js';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const EXPORT_DIR = path.resolve(__dirname, '../data/exports');
fs.mkdirSync(EXPORT_DIR, { recursive: true });

const alarms = [
  handleSensorAlarm({ deviceId: 'home01', caseId: 'Case_C01', livingType: '日間偽獨居', idleHours: 4.5, sensorType: 'LD2420' }),
  handleSensorAlarm({ deviceId: 'home02', caseId: 'Case_C05', livingType: '列冊獨居', idleHours: 2.0, sensorType: 'LD2420' })
];

const visits = [
  draftVolunteerVisitReport({
    caseId: 'Case_C01',
    livingType: '日間偽獨居',
    visitDate: '2026-12-09',
    volunteerNote: '下午到宅關懷時發現長輩白天腳無力差點跌倒，午餐也沒吃多少，表示自己在家很孤單。'
  }),
  draftVolunteerVisitReport({
    caseId: 'Case_C05',
    livingType: '列冊獨居',
    visitDate: '2026-12-09',
    volunteerNote: '長輩精神不錯，門磁與活動正常，已提醒按時喝水。'
  })
];

const html = buildEGroupHtml(alarms, visits);
const jsonPath = path.join(EXPORT_DIR, '2026-12-09_E組T12感測與訪視報告.json');
const htmlPath = path.join(EXPORT_DIR, 'e_group_community_dashboard.html');
fs.writeFileSync(jsonPath, JSON.stringify({ alarms, visits }, null, 2), 'utf8');
fs.writeFileSync(htmlPath, html, 'utf8');

console.log('=== E組 T12 感測警示與訪視紀錄 ===');
alarms.forEach((a) => console.log(`- ${a.caseId} (${a.sensorType}): ${a.alertLevel} → ${a.suggestedAction}`));
visits.forEach((v) => console.log(`- ${v.caseId} 風險標示: ${v.riskFlags.join('；') || '無'}`));
console.log('\n✅ 已匯出社區關懷儀表板：', htmlPath);
