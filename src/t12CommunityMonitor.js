/**
 * Capstone E組 / T12 社區獨居與偽獨居活動感測 ＋ 志工訪視紀錄整理模組
 * 對應痛點：痛點 16（社區獨居與偽獨居訪視）
 * 倫理規範：知情同意、非影像與非錄音偵測、可隨時拆除；AI 訪視紀錄須由社工確認。
 */

export const T12_DISCLAIMER =
  '本訪視紀錄為 AI 草擬稿，須由社區據點社工確認；高風險轉介評估仍屬社工專業判斷。';

/**
 * 處理感測器無活動超時警示（t12/alarm/<deviceId>）
 */
export function handleSensorAlarm({ deviceId, caseId, livingType, idleHours, sensorType = 'LD2420' }) {
  return {
    deviceId,
    caseId,
    livingType, // 獨居 / 偽獨居(日間獨自在家)
    sensorType,
    idleHours,
    alertLevel: idleHours >= 4 ? '高（須立即電話關懷）' : '中（持續觀察）',
    suggestedAction: `請關懷志工優先致電 ${caseId} 確認安全；若連續 2 通未接，立即啟動到宅訪視或聯繫緊急聯絡人。`
  };
}

/**
 * 將志工訪視語音簡記轉譯為標準化訪視紀錄與轉介風險標示
 */
export function draftVolunteerVisitReport({ caseId, livingType, volunteerNote, visitDate }) {
  const text = String(volunteerNote).trim();
  const riskFlags = [];

  if (/(跌倒|頭暈|腳無力|差點跌)/.test(text)) riskFlags.push('跌倒風險（建議評估輔具或居家環境安全）');
  if (/(沒吃|食慾差|瘦了|沒喝水)/.test(text)) riskFlags.push('營養/水分攝取不足風險（建議社工追蹤）');
  if (/(孤單|情緒低|想念|哭|不太說話)/.test(text)) riskFlags.push('心理支持與孤立風險（建議增加電話問安頻率）');
  if (/(血壓高|發燒|不舒服)/.test(text)) riskFlags.push('生理數值異常（建議提醒就醫或複測，系統不做醫療診斷）');

  return {
    caseId,
    livingType,
    visitDate,
    reviewStatus: 'DRAFT（待據點社工確認）',
    standardizedReport: [
      `【訪視日期】${visitDate}`,
      `【個案代號與居住型態】${caseId}（${livingType}）`,
      `【訪視摘要（AI 整理志工簡記）】${text}`,
      `【風險與轉介標示】${riskFlags.length > 0 ? riskFlags.join('；') : '目前無明顯異常轉介需求，維持常規關懷。'}`
    ].join('\n'),
    needsReferral: riskFlags.length > 0,
    riskFlags,
    disclaimer: T12_DISCLAIMER
  };
}

export function buildEGroupHtml(alarms, visits) {
  const alarmRows = alarms
    .map(
      (a) => `<tr>
      <td><strong>${a.caseId}</strong> (${a.livingType})</td>
      <td>${a.sensorType} (${a.deviceId})</td>
      <td>${a.idleHours} 小時</td>
      <td style="color:#b91c1c;font-weight:600;">${a.alertLevel}</td>
      <td>${a.suggestedAction}</td>
    </tr>`
    )
    .join('');

  const visitCards = visits
    .map(
      (v) => `<div style="border:1px solid #cbd5e1;border-radius:8px;padding:12px;margin-bottom:10px;background:#fff;">
        <div><strong>${v.caseId}</strong>（${v.livingType}）｜${v.visitDate}｜<span style="color:${v.needsReferral ? '#b91c1c' : '#166534'};font-weight:600;">${v.needsReferral ? '⚠ 標示需社工評估轉介' : '常規關懷'}</span></div>
        <pre style="white-space:pre-wrap;font-family:inherit;background:#f8fafc;padding:8px;border-radius:6px;">${v.standardizedReport}</pre>
      </div>`
    )
    .join('');

  return `<!DOCTYPE html>
<html lang="zh-Hant">
<head>
  <meta charset="UTF-8" />
  <title>E組 T12 社區獨居與偽獨居關懷儀表板</title>
  <style>
    body { font-family: "Microsoft JhengHei", sans-serif; padding: 24px; background: #f8fafc; }
    h1, h2 { color: #1f4e78; }
    table { width: 100%; border-collapse: collapse; background: #fff; margin-bottom: 18px; }
    th, td { border: 1px solid #cbd5e1; padding: 8px 10px; text-align: left; font-size: 14px; }
    th { background: #1f4e78; color: #fff; }
    .note { background: #fff7ed; border-left: 4px solid #ea580c; padding: 10px 12px; margin-bottom: 14px; font-size: 13px; }
  </style>
</head>
<body>
  <h1>Capstone E組：T12 社區獨居與偽獨居活動感測及訪視系統</h1>
  <div class="note">隱私與知情同意：全程採用非影像 LD2420 毫米波雷達／門磁感測，不設鏡頭與錄音；訪視草稿須由社工確認。</div>
  <h2>1. 非影像感測無活動警示清單</h2>
  <table>
    <thead><tr><th>個案代號</th><th>感測設備</th><th>無活動時間</th><th>警示等級</th><th>建議處置</th></tr></thead>
    <tbody>${alarmRows}</tbody>
  </table>
  <h2>2. 志工訪視標準化紀錄與轉介風險標示</h2>
  ${visitCards}
</body>
</html>`;
}
