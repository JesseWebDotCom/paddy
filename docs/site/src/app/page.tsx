import Link from 'next/link';
import { DemoCta, Footer, InfoCards, Kit, Nav, Section } from '@maipai/docs-kit';
import { features, release, site } from '@/lib/site';

export const metadata = { title: site.name, description: features.hero.lead };

// The landing page is built from data: features.json (hero and feature cards) and
// content/release.json (the newest section of docs/user/release-notes.md, written by scripts/sync-docs.ts).
const BASE = process.env.NEXT_PUBLIC_BASE_PATH || '';
// Pictures come from docs/img (copied to public/img by the sync). Alt text matches docs/img/alt.json.
const HERO = { src: '/img/hero-tab5.svg', alt: 'Paddy on an M5Stack Tab5 during a print: PRINTING, percent done, time left, four instruction cells, and Pause, Hold to stop and More buttons' };
const SHOTS = [
  { src: '/img/tab5-finished.png', alt: 'Tab5: DONE in green at 100 percent, a Remove the part row and a Clear the plate row, and Print again, Library and More buttons' },
  { src: '/img/tab5-filaments.png', alt: 'Tab5: the Filaments page with four AMS slots drawn as spools, with the type, percent left and grams, and In use and Low badges' },
  { src: '/img/tab5-health.png', alt: 'Tab5: the Health page with rows for filament left, AMS humidity, the camera and the light, each with a colored dot and one line of what to do' },
];

export default function Page() {
  const h = features.hero;
  return (
    <Kit product={site.product}>
      <Nav site={site} />
      <div className="herobg">
        <div className="wrap h2c" style={{ gridTemplateColumns: '1fr' }}>
          <div>
            <div className="eyebrow">{h.eyebrow}</div>
            <h1>{h.title.before}<span className="hl">{h.title.hl}</span>{h.title.after}</h1>
            <p className="lead">{h.lead}</p>
            <p className="small">{h.small}</p>
            <div className="cta">
              <Link className="btn pri" href={features.cta.href}>{features.cta.label}</Link>
              <a className="btn" href={`https://github.com/${site.repo.user}/${site.repo.repo}/releases`}>Releases</a>
              <DemoCta site={site} />
            </div>
          </div>
          <img src={BASE + HERO.src} alt={HERO.alt} width={520} style={{ maxWidth: '100%', height: 'auto', marginTop: 28 }} />
        </div>
      </div>
      <Section eyebrow="On the Tab5" title="See it on the screen.">
        <div style={{ display: 'flex', flexWrap: 'wrap', gap: 20, justifyContent: 'center' }}>
          {SHOTS.map((x) => <img key={x.src} src={BASE + x.src} alt={x.alt} loading="lazy" style={{ maxWidth: 'min(100%, 380px)', height: 'auto', borderRadius: 12 }} />)}
        </div>
      </Section>
      <Section alt eyebrow="What it does" title={`What ${site.name} takes care of.`}>
        <InfoCards items={features.areas.map((a) => ({ title: a.name, text: a.card, tag: '' }))} />
      </Section>
      {release.bullets.length > 0 && (
        <Section eyebrow={`Latest release ${release.version}`} title="What is new." sub={release.date}>
          <ul className="sq">
            {release.bullets.map((b) => <li key={b}><span>{b}</span></li>)}
          </ul>
        </Section>
      )}
      <Footer site={site} />
    </Kit>
  );
}
