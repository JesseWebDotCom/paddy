import Link from 'next/link';
import { DemoCta, Footer, InfoCards, Kit, Nav, Section } from '@maipai/docs-kit';
import { features, release, site } from '@/lib/site';

export const metadata = { title: site.name, description: features.hero.lead };

// The landing page is built from data: features.json (hero and feature cards) and
// content/release.json (the newest section of docs/user/release-notes.md, written by scripts/sync-docs.ts).
const BASE = process.env.NEXT_PUBLIC_BASE_PATH || '';
// Pictures come from docs/img (copied to public/img by the sync). Alt text matches docs/img/alt.json.
const HERO = { src: '/img/tab5-v7-hero-printing.gif', still: '/img/tab5-v7-home-printing.png', alt: 'Tab5: Pro dark Home during a print. The nozzle moves, the part grows, glow and heat lines show the real temperatures, and the progress card fills.' };
const SHOTS = [
  { src: '/img/tab5-v7-home-printing.png', name: 'Pro', alt: 'Tab5: Pro dark Home saying Printing in green, the part growing in the printer picture, Pause and Stop buttons, and a 42 percent progress card.' },
  { src: '/img/tab5-v7-playful-home-printing.png', name: 'Playful', alt: 'Tab5: Playful theme Home on a peach background with a smiling mascot, Pause and Stop buttons in pink, and a 42 percent progress card.' },
  { src: '/img/tab5-v7-detailed-home-printing.png', name: 'Detailed', alt: 'Tab5: Detailed theme Home with PRINTING and 42 percent in blue, the time left, four instruction cells, and Pause, Hold to stop and More buttons.' },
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
          <picture>
            <source media="(prefers-reduced-motion: reduce)" srcSet={BASE + HERO.still} />
            <img src={BASE + HERO.src} alt={HERO.alt} width={720} style={{ maxWidth: '100%', height: 'auto', marginTop: 28, borderRadius: 14 }} />
          </picture>
        </div>
      </div>
      <Section eyebrow="On the Tab5" title="Pick a look: Pro, Playful or Detailed.">
        <div style={{ display: 'flex', flexWrap: 'wrap', gap: 20, justifyContent: 'center' }}>
          {SHOTS.map((x) => (
            <figure key={x.src} style={{ margin: 0, display: 'flex', flexDirection: 'column', alignItems: 'center', gap: 8 }}>
              <img src={BASE + x.src} alt={x.alt} loading="lazy" style={{ maxWidth: 'min(100%, 380px)', height: 'auto', borderRadius: 12 }} />
              <figcaption>{x.name}</figcaption>
            </figure>
          ))}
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
