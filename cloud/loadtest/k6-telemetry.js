import http from 'k6/http';
import { check, sleep } from 'k6';

const BASE_URL = __ENV.ASCENSION_CLOUD_URL || 'http://127.0.0.1:30080';

export const options = {
  stages: [
    { duration: '5s', target: 12 },
    { duration: '15s', target: 35 },
    { duration: '5s', target: 0 },
  ],
  thresholds: {
    http_req_failed: ['rate<0.02'],
    http_req_duration: ['p(95)<500'],
  },
};

export default function () {
  const runId = `k6-${__VU}-${__ITER}`;

  const tuningRes = http.get(`${BASE_URL}/api/v1/tuning`);
  check(tuningRes, {
    'GET tuning 200': (r) => r.status === 200,
  });

  const evtPayload = JSON.stringify({
    run_id: runId,
    player_name: `LoadRunner-${__VU}`,
    event_type: 'checkpoint_reached',
    zone_or_checkpoint: 'DEMO_CKPT_Z2_Canyon',
    split_time_sec: 16.5,
    player_speed_cms: 1290.0,
  });
  const evtRes = http.post(`${BASE_URL}/api/v1/events`, evtPayload, {
    headers: { 'Content-Type': 'application/json' },
  });
  check(evtRes, {
    'POST event 201': (r) => r.status === 201,
  });

  if (__ITER % 5 === 0) {
    const runPayload = JSON.stringify({
      run_id: runId,
      player_name: `LoadRunner-${__VU}`,
      duration_sec: 85.0 + (__VU % 25),
      deaths: __VU % 3,
      checkpoints_reached: 4,
      boss_defeated: true,
      preset_name: 'standard',
      client_version: 'k6-simulator',
    });
    const runRes = http.post(`${BASE_URL}/api/v1/runs`, runPayload, {
      headers: { 'Content-Type': 'application/json' },
    });
    check(runRes, {
      'POST run 201': (r) => r.status === 201,
    });
  }

  const lbRes = http.get(`${BASE_URL}/api/v1/leaderboard?limit=10`);
  check(lbRes, {
    'GET leaderboard 200': (r) => r.status === 200,
  });

  sleep(0.1);
}
