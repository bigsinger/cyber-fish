// 离线验证使用说明。仅访问仓库中的静态文件，不启动服务，不保存截图。
const { chromium } = require('playwright-core');
const path = require('node:path');
const { pathToFileURL } = require('node:url');
const assert = require('node:assert/strict');

const guide = pathToFileURL(path.resolve(__dirname, '../../赛博鱼缸使用说明.html')).href;
async function check() {
  const browser = await chromium.launch({
    executablePath: process.env.CHROME_PATH || undefined,
    headless: true,
  });
  try {
    for (const width of [320, 390, 768, 1120, 1440]) {
      const page = await browser.newPage({
        viewport: { width, height: width < 768 ? 844 : 1024 },
        locale: 'zh-CN',
      });
      const blocked = [];
      await page.route('**/*', route => {
        const url = route.request().url();
        if (url === guide || url.startsWith('data:')) return route.continue();
        blocked.push(new URL(url).protocol);
        return route.abort();
      });
      await page.goto(guide);
      const report = await page.evaluate(async () => {
        await document.fonts.ready;
        document.querySelectorAll('details').forEach(d=>d.open=true);
        const media=Array.from(document.querySelectorAll('.sample[role="img"],.drawing[role="img"]'));
        for(const el of media){
          const img=new Image();
          img.src=getComputedStyle(el).backgroundImage.match(/^url\("([^"]+)"\)$/)[1];
          await img.decode();
          if(!img.naturalWidth||!el.offsetWidth)throw new Error('内嵌配图无法显示');
        }
        await Promise.all(Array.from(document.images, i => i.decode()));
        const links = Array.from(document.querySelectorAll('a[href^="#"]'));
        return {
          width: document.documentElement.scrollWidth,
          tabs: Array.from(document.querySelectorAll('#control .links a'), a=>a.innerText.trim()),
          text: document.querySelector('main').textContent,
          images: document.images.length,
          backgrounds: media.length,
          broken: links.filter(a => !document.getElementById(decodeURIComponent(a.hash.slice(1)))).length,
        };
      });
      assert.equal(blocked.length, 0, '文档尝试加载外部资源');
      assert.ok(report.width <= width, '页面发生横向溢出，视口宽度为 ' + width);
      assert.deepEqual(report.tabs, ['宠物','布置','组件','互动','设置']);
      for(const phrase of ['自动换景','60 分钟','自动换画风','30 分钟','32767','爱心泡泡','寻宝','追加导入 TXT','批量编辑','循环播放','随机播放','12 个类型','32 条自编额度']){
        assert.ok(report.text.includes(phrase), '使用说明缺少 '+phrase);
      }
      assert.doesNotMatch(report.text,/六位新伙伴|45 秒换|钓鱼记录|设为轮播|点“小憩”/);
      assert.equal(report.images, 2, '应恰好包含两张二维码图片');
      assert.equal(report.backgrounds, 6, "应有四张预览与两张接线图");
      assert.equal(report.broken, 0, '文档内有失效的锚点');
      console.log(width + ' 像素宽度通过检查');
      await page.close();
    }
  } finally {
    await browser.close();
  }
}
check().catch(error => { console.error(error.message); process.exitCode = 1; });
