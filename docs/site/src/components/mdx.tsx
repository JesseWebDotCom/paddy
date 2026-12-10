import defaultMdxComponents from 'fumadocs-ui/mdx';
import type { MDXComponents } from 'mdx/types';

// Page images are plain files under public/img (copied from docs/img at build). Add the base path, and keep the picture's own size.
const BASE = process.env.NEXT_PUBLIC_BASE_PATH || '';
function Img(props: React.ImgHTMLAttributes<HTMLImageElement>) {
  const src = typeof props.src === 'string' && props.src.startsWith('/') ? BASE + props.src : props.src;
  // eslint-disable-next-line @next/next/no-img-element
  return <img {...props} src={src} loading="lazy" style={{ maxWidth: '100%', height: 'auto' }} />;
}

export function getMDXComponents(components?: MDXComponents) {
  return { ...defaultMdxComponents, img: Img, ...components } satisfies MDXComponents;
}

export const useMDXComponents = getMDXComponents;

declare global {
  type MDXProvidedComponents = ReturnType<typeof getMDXComponents>;
}
